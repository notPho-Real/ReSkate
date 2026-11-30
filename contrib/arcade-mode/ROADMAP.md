# Arcade gameplay roadmap

Current work has moved to [Arcade Controls integration](../arcade-controls/STATUS.md).
The native results below remain historical evidence. Direct ground Switch is
deferred from the initial POC; the accepted Core baseline remains preserved.

Current acceptance and blockers: [ENGINEERING_STATUS.md](ENGINEERING_STATUS.md),
with the [complete campaign receipt index](NATIVE_TRIALS.json). Update these at
meaningful checkpoints, including evidence-only commits. Earlier checkpoints
below retain their historical results; they do not supersede the current status.

Current work: `arcade-stage-rc51-core-20261122`, based on integrated
`6d8dda8f9431aef21268c74455a5f1ec930df8d8` (official upstream `8515e164`).
Supported game: **20260929**. Experimental only; the accepted channel is unchanged.
Latest compiled checkpoint: `7c2cd2576b468baa6110f87058108fcf71fe6a6a`,
full green [CI46325044244](https://github.com/notPho-Real/ReSkate/actions/runs/46325044244),
149 Windows preflight and137 integration tests, verified experimental installer.
The accepted updater is unchanged. **Not owner-ready:** qualification of the
intermittent Revert-to-Manual contact failure, outstanding core regressions and
independent native Switch integration remain acceptance gates.

Acceptance convergence: P48 repeats the corrected P47 runner on the same DLL,
but stops on front-wheel1 plus rear-wheel2/3 contact97.58ms after sampled native
return. Native Manual intent remains1. All2,787 controller records are retained
without drops; OFF and normal close complete, preserving187 rollback snapshots.
Preparation takes3.22ms and returned LS stays neutral with RS-20000, so the prior
score-read delay and steering leak do not explain this failure. P48 remains a
failure. P49's stock Revert-to-Manual control sustains4.880s of sampled rear-only
support, but its lower speed and normal-to-fakie direction differ from P48's
fakie-to-normal return. It does not justify treating P48 as settling. P49 retains
2,402 records without drops, but lacks returned-controller source7 and is not a
complete capture acceptance. Physical thresholds remain unchanged.

The private observer now retains subsequent support and native scoring after a
front/rear contact instead of immediately aborting observation. The failed row
remains contrary, the unchanged continuity gate withholds later tricks, and an
explicit failure prevents acceptance. Offline replay retains P48's actual failed
row; no runtime, input trajectory or physical threshold changes are involved.

Core/Vert native evidence has four complete transactions on that exact DLL:

| Evidence | Physical landing Revert (board/hips) | Continuous Manual | Native pre-OFF whole-line bank | Controller capture |
| --- | --- | --- | --- | --- |
| P44 |171.62° /160.56° |3.468s |426points,40 observations |4,799/4,799; zero drops |
| P47c |171.85° /159.12° |3.409s |421points,40 observations |4,771/4,771; zero drops |
| P50 |174.30° /163.54° |3.410s |412points,39 observations |4,718/4,718; zero drops |
| P51,25cm offset approach |172.22° /163.00° |3.408s |426points,38 observations |4,796/4,796; zero drops |

These establish genuine vert/AIR, seamless native101→100 balance, an ascending
native Kickflip actor2, supported landing and native whole-line banking before
cleanup OFF. P47c retains43 handoff observations, with one unavailable physical
read inside the unchanged freshness bound. Fakie changes from true at landing
to false after the physical Revert. The returned controller packet is neutral LS
with partial RS at native return despite the still-held physical entry diagonal,
confirming `fa088ae3` steering ownership. The landing trigger has one Revert
consumer; it is not replayed as ground Switch.
P50 records no contact failures and40 fully qualified handoff observations. Its
OFF cleanup and normal close preserve the installed DLL and187 rollback snapshots.
It is a successful repeat, not an explanation or reclassification of P48.
P51 completes the second additional repeat, with43 handoff observations and two
unavailable reads inside the original freshness bound. Neither P50 nor P51
records a contact failure. Keep the runtime unchanged; retain P48's unresolved
contact qualification separately from these successful repeats.

P52 completes the separate Nose Manual regression on the same7c2 DLL:
3.302seconds across147 front-truck-only observations, native Manual intent2,
then native Nollie16 and ascending Nollie Kickflip17, supported landing and a
336-point native bank in37 observations before OFF. All4,783 controller records
are retained, contiguous and without drops. The retained video shows the Nose
Manual balance HUD; physical duration comes from native observations, not video
clock alignment. Normal close preserves the exact DLL and all188 rollback
snapshots, including the returned S04 Switch diagnostic. The exclusive lease is
revoked. Private receipt: `p52-native-summary.json`; this closes the separate
Nose Manual gap without changing gameplay code or qualifying P48's failure.

P45 remains a retained failure: a brief front-wheel contact after native return.
Its input gate sampled101, then blocked70.26ms on a diagnostic score-tree read
before sending Manual preparation (P44:1.98ms). The private runner now keeps
that read in the observer and sends gated input immediately;18 focused checks
preserve every input event and physical predicate. P47c measures2.61ms and passes
the original contact, rotation and balance thresholds. No contact tolerance was
relaxed. The separate diagnostic storage correction permits the bounded bank
tail and cleanup; P47c completes OFF with synthetic reset, released explicit
controller binding, the same native owner and supported state100.

Private SSD evidence: `ps2-controls-source/rc51-candidate-a235-hil/`, including
`p44-native-summary.json`, `p47c-native-summary.json`,
`p47-handoff-verifier/causal-comparison.json` and the exact workers/receipts.
All186 rollback snapshots and the score pack survive normal close; the hardware
lease is revoked. The new7c2 missed-callback publication path retains its10,696
offline checks but was not exercised by a diagnostic publication in these native
passes. Next: qualify P48's first physical divergence and complete outstanding
core regressions, then integrate the independently validated Switch change.
The two additional repeats are complete. Do not rebuild for this evidence update.

Earlier checkpoint (November29, retained evidence): `fa088ae3` passes full CI46313114672,
including149 Windows preflight and137 integration tests. P42 completes genuine
vert, physical Revert (171.7° board/162.5° hips), seamless native101→100 Manual,
3.480seconds of balance, ascending native Kickflip and supported landing.
Existing physical thresholds pass. All184 rollback snapshots remain; the Deck
is closed and released. Switch implementation is assigned to a separate engineer.

P42 is **not accepted**:35 of11,158 controller records drop during Revert, and
the log reader interrupts the bank tail. The410-point native whole-line bank is
observed only after cleanup OFF, so natural banking is still unverified. P24's
418-point pre-OFF bank remains the successful reference, not a substitute receipt.
The existing compact selected-controller capture now supports20seconds with a
finite duration-scaled row budget; queue sizes and strict loss accounting remain
unchanged.38,232 production capture and4,431 telemetry checks pass, including
30/60/120Hz payload edges and overflow rejection. A private reader correction
passes20 checks for intermediate native log rotation and invalid/unread archives.
Next: build this diagnostic correction, then require complete controller evidence
and pre-OFF banking on repeat exact-candidate runs. No physical gate is relaxed.

P37 passes the corrected AIR→ground publication boundary, measures a physical
Revert and3.689seconds of Manual, but loses65 controller records. P39 rejects
an additional front-wheel contact during rear Manual. Neither proves the full
mandatory vert combo or native banking. Contact freshness remains unresolved.

The retained P37 packets expose a separate input leak: Manual admission returns
the still-consumed entry diagonal to native steering for178 packets. The session
now retains only that original throw until release or a fresh direction change;
Manual support, correction and RS ownership remain independent. Focused replays
cover both balance identities, LT/RT,30/60/120Hz, six-second holds and cancellation;
the previous implementation fails the new handoff regression. P41b on `1b6f5026`
reaches native Revert and Manual, then rejects a front-wheel contact19ms after
the first Manual sample. The full combo remains unaccepted. A cleanup defect
loses the final controller packets;16 offline checks now cover diagnostic draining
after physical rejection. No physical threshold is relaxed.

The `fa088ae3` correction retires landing Revert steering at its observed native
101→100 return, rather than waiting for delayed client Manual admission. The queued
successor retains neutral LS and its existing RS preparation. The previous source
fails this regression;14,225 input-session checks,648 takeoff,326 jump-idle checks,
landing LT/RT handoff parity,96 trigger-dispatch and409 setup checks pass. P42
reaches the full physical chain on that exact candidate. This is an input
boundary correction, not proof of the cause of P41b's physical contact.
Native Switch and the complete combo remain **not owner-ready**.

Earlier retained evidence:
P32 measures176.3° board/163.3° hips Revert and1.425seconds of uninterrupted
physical Manual. A test-only endpoint bookkeeping defect withheld the remaining
hold and combo;44 offline checks correct that defect without changing thresholds.
P33 retains10,152/10,152 original/returned controller records with zero drops,
but loses the reserved landing RT before physical Revert. Later inputs are withheld.
All180 rollback snapshots survive normal close. The full native chain is unaccepted.

The ac36 correction retains independently validated curved landing support when
a busy input reader is newer than the original ground frame. This shares the
existing contact-publication history contract; it does not admit a stale frame,
extend a deadline or execute Revert. A newer correlated frame must still confirm
landing. The prior source fails the added regression;10,157 focused vert checks
pass, including LT/RT parity and invalid support/ownership rejection. Exact-candidate
native verification remains required.

P31 exposes an input ownership handoff defect: independently admitted balance can
publish before the queued Manual adapter owns its stick. Recognition changes to
balance context and dispatch cancels that same pending successor. The correction
retains ground recognition and waiting only for the qualified landing101→100
reservation's matching Manual/Nose Manual. Normal physical admission still owns
execution; opposite balance, unrelated episodes and OFF retain rejection.
The prior session fails the new regression.7,881 session,648 takeoff-follow-up and
326 jump-idle checks pass. Exact-candidate native continuation remains pending.

P31/P32 capture loss remains historical evidence; P33's complete capture does not
retroactively complete those trials. Switch remains blocked and the candidate
remains **not owner-ready**.

The27b correction preserves landing lineage through vertical lip contact until
curved support or cancellation; repeated contacts do not renew confirmation.
P31 reaches physical Revert, while P30 stopped before it. This representative
result does not establish universal landing reliability. Original trigger
deadlines,100ms physical confirmation and geometry checks remain unchanged.

P28's takeoff correction is now compiled into91e52f67. Original AIR confirmation
uses its immutable native start within the unchanged100ms support-to-departure
deadline. P29 establishes recognized takeoff on that exact candidate; it does not
establish the mandatory uninterrupted Vert→Revert→Manual combo.

The compiled source correction covers P22's correlated-ground publication path.
A fresh native ground frame can precede the contact bridge without generating
a frame-mismatch callback. It now anchors the existing 100ms landing handoff,
just as the mismatch path does. Owner, flight, actor and stance must match;
ground publication grants no physical Revert authority. Independent curved
support is still required. Repeated ground samples cannot renew the deadline.
The retained timing replay fails against prior source;8,317 focused vert checks
cover LT/RT parity, expiry and invalid publication/ownership/geometry. This
correction reaches the physical chain and native bank in P24 below; strict
handoff/input acceptance and native Switch remain open.

Mandatory gates remain **unaccepted; not owner-ready**:

- External Switch references are research only; no implementation was copied.
  The modern catalog contains16 fakie-to-switch clip names plus speed/direction
  blendspaces, a superlayer and the retained native sequence with animation tags.
  The cached supported executable independently publishes provider output188
  from core5e8; producer1016920 accumulates/resets that timer from native motion
  state. Live property-name authentication and graph consumers remain unresolved.
  Existing clip playback is render-only. The proposed actuator must own the native
  shuffle sequence and verified completion commitments, preserving physical board
  support and momentum; neither standalone mirroring nor timer writes satisfy it.
- P27 on `908a1702`, Arcade OFF:2,801/2,801 original controller records,
  zero drops,40 unblocked B polls and297 physical/animation samples. The native
  Boolean producer capture observes a mirroring commit from callsite10cb6cc
  inside callback10cb650, with zero dropped producer rows. This callback applies
  a Boolean animation tag, including inversion of the source value; it is not
  a general stance-toggle API. The authored FakieToSwitch weight curve advances
  before that commit. P14's failed injection shows no such curve activation:
  the earliest observed divergence is animation execution after EAT admission,
  not controller delivery. Live tag-instance attribution is still unproved.
  The cached transitions distinguish Push.Node active versus coasting paths;
  inactive push selectors alone do not explain failed coasting recovery.
  Ankle order relative to the board does not exchange across B in P27; the
  preceding physical Revert changes foot order along travel. Neither this nor
  the raw-bit change proves the required forward-riding bidirectional toggle.
  No production Switch actuator is selected. Do not repeat predicate injection
  or use the Boolean setter alone. P27 is closed;175 rollback snapshots intact.
- P25/P26 stock controls (Arcade OFF) now provide successful fakie→Switch
  recovery references under Goofy and Regular preferences. Hold Fakie Push ON
  preserves fakie through native push; B then recovers. Ordinary forward B and
  recovered Switch B do not provide the inverse toggle. P26 retains all 2,801
  controller records without drops, including 40 unblocked original/returned B
  polls, and 362 physical/animation observations. LS Revert preparation changes
  the leading-foot order before B; do not credit that earlier turn to B recovery.
  Changing the preferred stance and remounting did not establish normal Regular
  riding: the native HUD scored the initial turn as Switch. Preserve that limit.
  The native writer proves request bit20 is Anim.Mirrored XOR Push.Mongo; P25
  has 34 state100, push-clear counterexamples to bit-only completion. Bit13CF is
  a frame publication; bit1807 is the sign of a derived float. They are not three
  independent stance confirmations. The observation reader now distinguishes
  verified Boolean defaults from missing per-player values. Input actuation is
  unchanged; exact actor initialization and a bidirectional actuator remain open.
- Switch: P14 schedules the native ChangeStance branch at priority4 without
  changing leading foot. P18s also finds no change from stock B double-tap with
  actual TwoFeetOnBoard eligibility. The unresolved boundary is native actor
  selection/execution; additional input-timing changes are not justified.
- Vert→Revert→Manual→Ollie→ascending Flip→whole-combo bank: P21 measures
  209.30-degree board and207.76-degree hips turns on actual support, then
  3.448seconds of supported Manual (127 qualified samples), with visible stable
  balance HUD. Ollie was withheld by the test worker's redundant post-hold
  observer reset. The worker now retains the same qualified Manual stream;
  23 replay checks preserve the physical, freshness and balance limits.
  P22 stops earlier: the landing reservation is lost before native Revert101,
  despite subsequent Manual entry. It motivates the source correction above.
  Neither trace establishes the full combo or its native bank.
- P24 on `06e5ccb5` completes genuine vert flight, physical Revert (board206.74°,
  hips201.44°),3.398seconds supported Manual, Ollie, native Kickflip2 while
  rising at2.209m/s, and full-wheel landing without sampled bail. The original
  native line retains air, BS Revert, Tail Manual and Kickflip actions, then
  moves all418points to the previous-line bank before OFF (40 stable-root
  observations). Retained video shows a stable Manual HUD. This is native
  scoring evidence, not the Arcade model total.
  Limits:13 four-wheel riding samples occur after Revert before physical
  Manual, though the native line never terminates. Strict uninterrupted
  one-truck handoff is not established. The five-second input capture retains
  20 focused raw-RT polls but drops68 of3,070 records and ends before Ollie-out;
  later uinput delivery and native actor observations are not a complete
  original game-poll capture. These limits do not become acceptance by omission.
- Exact-candidate P20 verifies normal OFF/controller restoration:549 focused,
  unmasked packets pass through unchanged, including LT/RT, steering and A/X;
  180 OFF camera ticks have zero writes. All3,101 OFF capture records survive
  without drops (complete-source remains false). ON records172 ticks and198
  camera writes. No direct active-actuator OFF claim.
- Preserve earlier native Ollie/Nollie, Manual→Pivot→Manual, ascending Flip and
  bank evidence, generalized wallplants, Casper and the integrated vert route.

P24 is closed and all 174 rollback snapshots are preserved. P23 stopped before
takeoff on a log-reader rotation race;15 offline filesystem checks reproduce
and correct mixed-inventory reads without changing physical thresholds. P24's
observer completes without errors. Exact physical traces and private test-worker
corrections remain outside Git. No feature expansion or additional CI for those
test-only changes. Native Switch is still blocked at actor/foot execution;
the reviewed assets do not establish another supported stance route.
P25/P26 are closed, native preferences restored, all 174 rollback snapshots intact.
The next Switch work compares stock recovery's actor initialization and persistent
mirroring producer against P14. The producer identities and raw-bit counterexample
are established; scheduler dequeue and source/destination parameters are not.
A bounded dev-only native Boolean setter probe forwards original calls unchanged.
P27 binds Mirrored/Mongo only: TwoFeetOnBoard and SwitchFromFakie are outside its
observed provider tables. Its zero expression scope identifies a native animation
tag path; it does not establish universal producer coverage. No further predicate
injection before the actor/foot-placement contract is established.

Prior completion work (November24): `3bcce5b6` passes full CI45410663204
(148 preflight and137 integration tests), but is **not owner-ready**. The retained native
Switch capture observes ChangeStance graph entry through SwitchFromFakie, then
exit with inactive push selectors and no foot change. Repeating trigger timing
is not the next action; resolve the native actor/selector boundary.
The corrected ramp publication path now reaches genuine native vert flight in
both retained trials. P10 executes native Revert101 then physical Manual support:
board207.85degrees and independent hips188.43degrees from the first Revert actor
frame, within unchanged physical tolerances. This does not establish three seconds
of successor Manual or the full combo bank. P11 exposes a distinct input handoff:
RT is correctly claimed on the first ground publication, but the third original
ground step precedes physical contact publication and cancels the pending edge.
The new source retains only that already-owned ground edge for100ms from its
immutable original sample. Fresh physical curved support still gates execution;
changed owner, actor, stance, action, episode, rail contact or expiry cancels.
8,130 vert checks,6,710 production-session checks,96 trigger dispatch checks,
95,477 dev runtime/geometry checks and LT/RT handoff parity pass. The reservation
correction still requires a compiled candidate and native full-chain acceptance.
P10's corrected paired ON/OFF capture verifies focused OFF controller packets
pass through unchanged, including both analog triggers, sticks and A/X. Camera
OFF records180 ticks with zero writes, versus174 ON ticks with218 writers.
Both input captures retain all records without drops; complete-source is false.
ON LT was not observed in that trial; previous native Nollie evidence is inherited.
All170 rollback snapshots are preserved; game closed and hardware authority revoked.

Prior `627f8b15` mandatory vert evidence fails before Revert/Manual. Its original
frames show touchdown followed by rear/both/front wheel-contact publication changes.
An offline replay reproduces loss of the landing reservation against the older
AIR clock. Integrated source retains the first authenticated live-touchdown timestamp
through a bounded100ms publication handoff. Only fresh physical curved support
permits execution, and neither contact churn nor input polling renews the deadline.
7,605 vert checks,6,710 session checks and LT/RT handoff tests pass; native physical
Revert, sustained successor Manual and full combo banking remain unverified.
That session preserved all168 rollback snapshots.

Prior `6d77be83` evidence: a corrected approach fixture releases forward input
on physical ramp contact before takeoff; all captured AIR packets are neutral.
Its3,072-event capture loses no records. The return proves vertical lip contact
62ms after the last admitted descending AIR observation, then qualifying curved
support119ms after AIR. RT reaches game input but the expired AIR witness prevents
Revert actuation. Source now retains a separate100ms handoff from the first proven
lip contact, without renewing it or granting vertical-contact execution authority.
The250ms landing window starts at that first contact. The retained-shape regression
fails before this change;7,555 vert checks,6,710 session checks and LT/RT handoff
tests pass afterward. Physical Revert and the full native bank still need acceptance.
Independent OFF capture retains3,100 events with no drops; A/X button packets
pass through and180 native camera ticks have zero Arcade writes. Steering is not
established by that capture. LT/RT reach SDL
but are zero before Arcade remapping in this OFF trial; trigger restoration is not
claimed from those packets. All167 rollback snapshots are preserved; game closed.

`f10bb23c` keeps neutral input through
native stance preparation, but its complete604-event RT capture still shows no
leading-foot or foot-placement change after native queue admission. Switch is
not accepted; do not repeat the same input timing experiment.
The exact candidate verifies genuine vert takeoff/natural return at1.798/3.773s.
Fresh LT Level Out retains589/589 input events and44 native AIR updates; initial
platform contact has partial truck support, followed by four-wheel ramp support
at4.468s without bail. The added passive observer records the selected native
landing curve; this representative result does not establish universal landing reliability.
The mandatory Revert/Manual trial fails earlier than its balance stop: the
complete680ms LS recipe produces only about45degrees of board/core-heading rotation and
no fakie change. Manual then slows below0.5m/s before the three-second gate; no
Ollie, full combo or native bank is accepted. Source now restores the retained
stock landing trajectory's40ms neutral ramp,200ms bottom crossing,310ms opposite
endpoint and580ms release into neutral. The established Manual/Pivot recipe is
unchanged.6,748 actuator checks,6,710 production-session checks and LT/RT landing
handoff/parity cases pass. Compiled `6d77be83` still lacks native physical180-degree
evidence. The prior core-heading measurement was not an independent hips measurement;
subsequent captures include the physical hips basis. Scoring thresholds are unchanged.

Prior checkpoints: `dbc0ca44` verifies genuine vert takeoff,
natural four-wheel return and LT Level Out in native gameplay. Its complete
581-event capture loses no records;39 independent AIR observations match the
submitted native trajectory, followed by supported four-wheel landing.
The mandatory combo recipe withheld RT because its landing gate opened after
the retained descent witness expired. Offline replay corrects the recipe timing
without changing physical or freshness requirements. The same capture also
reveals a production cancellation: native200 advanced to201 between callbacks
while live201 entered idle mode. The source now retains this forward publication
under the unchanged owner, actor, episode, contact and original100ms limits.
A later correlated physical AIR observation is still required for authority.
The retained-trace regression fails before the correction;7,487 controller
checks pass afterward. Compiled `46f15083` verifies genuine takeoff and natural
four-wheel return. Its complete577-event LT trial exposed a separate scheduling
failure: five client callbacks finished the destination fan after the original
150ms input deadline, so no handoff occurred. Discovery now uses a bounded25ms
query-work budget instead of one native physics tick. Client geometry can run
before the current motion observation; final clearance yields to another
callback when discovery spent the old source's freshness allowance. Only the
miss cursor survives, with unchanged150ms input and50ms motion-age limits.
All25 destinations and72 clearance rays remain required. Both cost and callback
ordering regressions fail before their corrections. Offline coverage includes
30/60/120Hz, both callback orders, obstruction, cancellation, owner replacement,
competing native tricks and expiry. The initial `521b3713` build was cancelled
after the offline callback-order reproduction; no native trial used it.
Compiled `9971834a` verifies that scheduling correction in native gameplay:
the fan advances18/25, defers clearance, then submits native AIR Level Out.
Natural takeoff/return passes at1.842/3.403seconds with four-wheel support.
The Level Out trial retains585/585 input events and47 AIR-update observations,
but enters bail402 at3.374seconds with an upward-pitched board. Landing and the
mandatory combo remain blocked; another identical trial is not justified.
The Switch diagnostic now proves native queue admission at priority4 into an
empty action lane. No leading-foot change follows. Its neutral lease retires
before native pushing/support changes complete. Source now preserves neutral
ownership through an issued request's supported state100 preparation; unknown
support, airborne/bail, owner changes, competing input and the original one-second
ceiling still cancel. A retained-shape regression fails before the correction;
2,546 focused checks pass afterward. This reservation correction needs native
verification and does not establish physical Switch success.
**Mandatory owner-ready gate:** genuine Vert → physical landing Revert →
continuous physical Manual/Nose Manual → Ollie → ascending Kickflip → supported
landing and authoritative native bank of the entire line. This sequence has not
yet passed native acceptance. Preserve the verified Manual/Pivot chain below.
Native Switch and exact integrated acceptance also remain open.

Last fully green compiled checkpoint **70e31bb6691b29e6a786bec083e04140c160bb85** passes
all required gates in [CI 45398102756](https://github.com/notPho-Real/ReSkate/actions/runs/45398102756),
including148 Windows preflight and137 integration tests.
Runtime SHA256: `98d4b800de16697710f267119c336cab51737ef4e2d9a9d3fd819aed2058d93b`.
Switch and the full Revert/Manual line remain unaccepted.
Preserved `cb368987` camera evidence now establishes actual orbit both directions
and neutral recentering to4.96degrees:175 complete ON ticks,161 returned Arcade
camera writes,180 complete OFF ticks with zero Arcade writes, and native camera
restoration on console focus withdrawal. Neither capture lost records. Console
focus released the camera before OFF, so direct OFF of an active lease and
Switch-follow remain unverified. The game is closed; all167 rollback snapshots
and the score pack are verified, and hardware is released.

Preserved native Manual/Pivot evidence: **a235c2782027b63539ea63e506e4cb735831ab92** passes
all nine required gates in [CI 45241154647](https://github.com/notPho-Real/ReSkate/actions/runs/45241154647),
including 148 Windows preflight and 137 integration tests. Runtime SHA256:
`de9dde688560c167f2e80999616ef57ff4d09b6e63fd996808a1c8c3ca807241`.
The exact loaded DLL was verified in Mega Park at native/cached 60Hz. The latest
trial sustained a sampled 3.313-second physical Manual, completed Pivot at 701ms,
continued supported fakie Manual, then executed Ollie and an ascending Kickflip
(first observed upward velocity 3.632m/s) and landed on all four wheel contacts.
Pivot board/hips rotation was 206.93/179.95 degrees, within the unchanged
180±30-degree rotation and 30-degree coherence limits. The same native owner
persisted throughout. The native current line reached 203 points and moved to
the previous line at 19.508s, before OFF at 32.464s. Video corroborates the
balance HUD, Pivot, flight and continued riding. This establishes the compound
chain and native bank, not the displayed multiplier.
A separate immediate A-release/X trial executes native Kickflip during ascent
(first observed upward velocity 4.574m/s), lands on both trucks, and moves its
13-point native sequence into the completed line before OFF. This verifies one
native bank, not multiplied scoring or a compound chain. OFF capture retained
2799/2799 events with no drops; native A passed through without an Arcade jump.
The corrected camera capture records 105 returned Arcade writes, successful
FreeCamera mode1→native mode0 restoration on console focus withdrawal, and
178 subsequent OFF ticks with no Arcade writes. Both captures have zero loss.
It does not establish right-stick orbit or direct OFF of an actively owned camera;
the console already released that lease. Earlier missing-lease/focus failures
remain historical. Switch remains blocked at native ChangeStance admission:
the Regular transition targets ChangeStance but its inspected predicate has no
Input_ChangeStance reference; the Fakie transition explicitly consumes that input.
No verified alternate native command owner/type/phase has been established.
Another identical B timing trial is not justified. Preserve
historical Nollie and vert evidence; no new native acceptance is inferred for
unchanged mechanics. **Not ready for owner testing:** the earlier handoff was
premature. Resolve native Switch and the remaining camera/native acceptance
gaps before owner testing; preserve the verified compound chain and do not
expand the catalog. The first qualified
post-Pivot log batch now primes the test gate instead of being discarded; the
second advancing batch and all existing physical/freshness limits remain required.
The old-failing/new-passing fixture and negative cases pass 22 offline checks;
the corrected gate admitted the complete native chain above. The game is closed,
all 158 rollback sets and the score pack are preserved, and hardware authority
is revoked. Source/DLL identities are unchanged; no duplicate CI was run.

Historical compiled checkpoint **922f303d** passed all nine required gates in
[CI 45130208910](https://github.com/notPho-Real/ReSkate/actions/runs/45130208910):
148 Windows preflight tests, 137 full integration tests and experimental Deck
packaging. Runtime SHA256:
`81dff98584ffec0167364faf369e6372362af4c46e369bda20181efc5fb620e0`.
The earlier test-only C4244 failure was corrected and separately validated before
this build; its failed-run evidence remains historical.

Resource-constrained RC5.1 scope: preserve the integrated catalog, wallplant,
Casper and vert work; no expansion. The 922 native trial sustained a sampled
physical Manual for 3.315s, performed native `bsmanualrevert`, continued supported
fakie `tailmanual`, then executed `ollie` and landed. All 67 consecutive original
Pivot motion rows are retained: board/hips meet the unchanged 180±30-degree and
30-degree coherence criteria at 697ms, within the existing 1100ms window. The
old diagnostic rejects prematurely at 608ms; that does not cancel physical balance.
The source correction now continues observing supported hips convergence within
the original 1100ms window. It changes no motion or tolerance: 218,271 lifecycle
checks pass under ASan/UBSan, and replay of all 67 retained native rows completes
at 697ms. The previous implementation fails the new delayed-convergence case.
The original scoring producer advances 103→118 and then moves 118 from current
to previous line. The displayed ×5/590 is not proof of a multiplied native bank.

The separate ascending-Flip trial withheld A/X when a readiness observation aged
101ms; the same game process remained alive. The test harness now reports
readiness loss accurately and may await a fresh observation only while already
neutral inside the original prerequisite deadline. Active input still requires
the unchanged 100ms freshness. 158 focused runner tests pass; no runtime rebuild
is needed for this test-only fix. The subsequent 922 trial delivered A release
and fresh X together: native Kickflip appeared at 1.638s with upward velocity
4.834m/s, before the sampled 1.821s apex. Independent board-basis samples unwrap
361.65 degrees of physical flip, followed by same-owner supported riding.
The native action record is `kickflip` and awards 75 points. Its settlement was
first sampled after OFF, so normal pre-OFF banking is not inferred.
The subsequent compound trial sustains a sampled 3.290s physical Manual,
executes `bsmanualrevert`, continues supported `tailmanual`, then launches and
executes native `kickflip` before supported landing. Its 67 consecutive original
Pivot rows meet the unchanged rotation/coherence criteria at 705ms; final board
and hips rotation are 194.25 and 202.44 degrees. The native producer settles
333 points from current to previous line at 19.347s, before OFF at 31.661s.
This verifies representative native chain banking, not the displayed multiplier.
The retained video shows balance HUD, physical Pivot, flight and continued riding.
The earlier session restored exact prior 5ae files with 156 rollback sets and
the score pack preserved. Switch remains
blocked at the unverified native ChangeStance consumer owner/value-slot/phase;
another identical B-gesture trial is not justified. Separate Nose Manual,
Grind-chain, multiplied native banking/bail and full OFF control/camera acceptance
remain open. Exact-candidate Pivot observation evidence is recorded above.

The 922 vert follow-up recognizes genuine takeoff and natural curved-ramp
return. Fresh LT submits Level Out, reaches native-owned AIR, and returns to
two-truck support at 3.800s with continued riding through 8.549s. The retained
landing publication gap preserves lineage until original support; landing
Revert was not tested. This session restored exact prior 5ae files, preserving
157 rollback sets and the score pack, and revoked hardware authority.

Candidate 12644089 compiled the Windows preflight, but 13 tests shared an outdated
DEV fixture assertion expecting immediate rejection of incomplete Pivot motion.
The test-only correction expects bounded tracking, exercises delayed supported
hips convergence through production callbacks, and preserves rejection after a
real motion gap. It does not change gameplay source or require another DLL build.

The 7feb native no-input trial recognized real AIR and retained direct-touchdown
history through original supported riding. Natural return still lands behind the
ramp. Its fresh-LT Level Out trial submitted a bounded plan but produced a large
next-step velocity spike and cancelled; physical Level Out is **not accepted**.
Pinned executable inspection identified the missing AIR201 curve-change
notification when using the pop setter. The integrated follow-up uses the native
AIR updater and leaves selection/rebasing to its ordinary tick. Its packet uses
the current AIR-specific tuning pair through the verified native accessor;
state200 and contact launches remain unchanged. Its 33 contract checks pass with
old-route and generic-settings failures. The later checkpoint below supplies
Windows compilation and representative native motion evidence.

The later **5f9eea19** neutral-before-takeoff trial establishes representative
normal return onto the curved ramp and continued riding. Fresh LT physically
leveled the board and reached platform support without the previous velocity
spike, but the controller falsely cancelled on native curve adoption. Full
Level Out and landing Revert acceptance remain withheld. The integrated
follow-up hands future Level Out motion back to native AIR only after successful
submission and transactional body writing. It cannot emit another transfer or
alignment; actual support and a fresh trigger still govern landing/Revert.
Checks pass: 6,956 controller, 90,466 geometry/runtime and 33 trajectory contracts.
That session restored the prior installation with 153 rollback sets preserved.

Candidate `10954ec7` failed Windows preflight because the ground-writer source
fixture included the new vert handoff block. The fixture now extracts its angular
write and completion separately; 2,741 checks pass in both release and DEV with
ASan/UBSan. A further captured-packet correction measures landing speed along the
actual support plane: the steep ramp had 9.05m/s tangential speed but only
0.99m/s horizontal speed. The 1m/s minimum and all contact/ownership requirements
remain; 6,983 controller checks pass, including pure-impact and flat-ground
negatives. The green `096bbf03` build includes both corrections.

Native `096bbf03` passes representative no-trigger curved takeoff, supported
return and continued riding. The separate LT trial rejects a state-publication
chain before any plan or motion write; RT was skipped. All original callbacks
are present, but the retained original/live pair and actor/episode fields were
not captured. Conditional ground-to-state200 and idle-AIR successor corrections
pass 7,059 controller and 90,466 runtime/geometry checks with unchanged
freshness/step limits. Each original must confirm the preceding live state before
a correlated physical AIR frame can establish eligibility. Those conditional
corrections compile in418, but do not establish native acceptance.

The `418aa996` no-trigger trial captures the previously missing original/live
pair: a valid two-step takeoff confirmation bypassed code that ran only for
longer gaps. No transfer plan or LT/RT trial followed. The integrated correction
uses the same exact proof across that boundary and retains only confirmed200/201
successors; 7,195 controller and90,466 runtime/geometry checks pass. Windows
compilation passes in922; native vert acceptance remains pending. Exact prior files are
restored, all155 rollback sets preserved, and hardware authority revoked.

The earlier `6f132763` Mega Park trial observed a **3.301-second sampled physical Manual hold**:
97 of 100 observations qualified, with a maximum 107ms qualified gap, stable
rear-truck support and owner, and visible balance HUD. RT caused physical board
and body rotation and a fakie change, but Pivot proof rejected a 42-degree
board/body difference at the first successor observation. Later exact hips
convergence, Ollie-out, the full chain and native banking remain unverified.

That `6f132763` Switch trial delivered both RT-triggered B double taps and retained neutral ownership,
but neither changed the native leading foot. Native push still ended observation;
the second push flag appeared before automatic X resumed. The cause remains
unresolved. The neutral hold passes 2,371 sanitizer and 203 production publication
checks; those checks establish input ownership, not native stance execution.

The compiled `fbb09e16` batch also withholds scalar speed assistance throughout that
same stance reservation (244 production-path checks). Existing DEV Pivot rows
now retain current board/hips bases through the original 1100ms observation
window, including after rejection. Owner/episode loss, release and OFF close
the trace; this changes neither the physical mechanic nor its acceptance.
Strict telemetry and composed lifecycle tests pass in release and DEV builds.

Earlier `ec28f738` evidence observed ordinary Ollie1 rise and landing. Its LT
reached kernel/SDL but never captured game input; that trial cannot test Nollie.
The newer `fbb09e16` moving-route trial delivered LT through kernel255/SDL32767
to nine raw game-input polls, with an 80ms press/release interval and stable
owner/route. Returned LT0 matches existing Arcade trigger consumption. A was
withheld: all 12 second-gate physical samples exceeded the recipe's 8m/s limit
(9.57–9.92m/s), with stale log arrival later. No Nollie was attempted. The
capture drained574 rows without drops but ended incomplete; the earlier LT loss
layer remains unisolated, rather than an ongoing demonstrated delivery failure.
Exact LT/A replay passes 788 checks: delivered LT selects16, omitted LT selects1.
Pressure remains unsupported without an exact native actor.

The separate `fbb09e16` coast trial timed out before RT. Captured automatic X
stopped with raw stick neutral; native push began176ms later and cleared400ms
after neutral while returned buttons stayed zero. Late log arrival and physical
push prevented the coast prerequisite. No RT/B or Switch result was obtained;
this does not establish the cause of native pushing.

The corrected coasting recipes ran once each on **fdf00b79**. Physical LT tap
followed by A charge/release executed **native Nollie16**, with measured rise and
full wheel support on return, stable owner and complete714/714 capture. A separate
A-only control executed **Ollie1**, with no LT/RT input, physical rise and supported
return, and complete693/693 capture. Both had zero drops. This establishes those
representative native launch identities, not Pressure or every stance/combo.

Ground RT delivered a complete native B double-tap but **did not change leading
foot**. All615/615 capture rows were retained without drops; no pushing occurred
during the gesture or observation window. Heading and continued travel were
preserved, without a ground Revert. Native double-tap processor acceptance or
ChangeStance graph entry is still unobserved. Final XInput packets prove delivery,
not that consumer boundary; no justified retiming or alternate setter is known.
Exact receipts and independent analyses are retained externally under
`rc51-ps2-controls-native-fdf00b79-package-bound`.

Published follow-up fixes preserve passive Nollie/Pressure setup across native
pushes (the pushing flag was incorrectly treated as a bail), and preserve final
neutral Switch ownership while a live leading-foot change awaits publication.
The setup correction passes 862 selection and 96 composed dispatch checks;
the stance correction passes 759 production-adapter checks plus its focused
ownership suites. Both include old-source failures and sanitizer coverage.
These fixes are included in the green `fdf00b79` build. Its separate native
launch comparisons establish Nollie16 versus Ollie1; Switch remains blocked.

The newer source also preserves bounded ramp history across native push onset
and clearing, and excludes authenticated zero-fraction local self hits without
using their borrowed contact point as destination geometry. Focused sanitizer
checks pass: 6,812 vert, 90,117 geometry/runtime and 106 contact-reader. Native
qualification and transfer remain unverified; details are below.

Implementation, compilation, offline tests, native observation and owner acceptance
are separate states. Historical captures support only their recorded source and
conditions. No current feature has blanket owner acceptance from this checkpoint.

| Priority / milestone | Expected play and current implementation | Verification / remaining issue | Complexity; next action |
| --- | --- | --- | --- |
| 0 / RC5 integration | Existing controller ownership, animations, Casper, wallplants, scoring, Trickpedia, camera and OFF restoration retained with upstream pose/mount facilities. | Base compiled and CI passed. Exact integrated native walkthrough remains incomplete. | M; consolidated native regression after source corrections, with exclusive runner and rollback. |
| 1 / RC5.1 immediate/repeated flips | Immediate A→X recognizes the physical edge through the admitted pop. Ordinary flips share the owner-validated transient-zero reread. Neutral third X extends the owned double into Triple Kickflip. | 2,635 held-flip sanitizer checks pass. Exact a235 native immediate Kickflip starts during ascent and lands; post-Pivot Kickflip also ascends and banks in a compound line. Triple physical rotations remain unverified. | S; preserve passing ascent evidence; verify repeated execution only when needed for the integrated checkpoint. |
| 1 / RC5.1 fixed ground controls | LT setup and native Switch adapter use the shared journal. Original held-A intent survives native crouch retirement; setup now survives native pushing. Switch authenticates exported instances and retains neutral ownership through bounded publication. No ground Revert fallback or heading/velocity writes. | fdf native LT→A executes Nollie16; A-only executes Ollie1, both with physical flight/support and complete captures. RT still produces no leading-foot change after a complete B gesture without pushing. Pressure actor unsupported. | M; establish native double-tap consumer/ChangeStance acknowledgment or a supported native stance route; preserve verified launch behavior and continue independent gameplay work. |
| 1 / RC5.1 Manuals/Pivots | Established Manual RT retains its original150ms publication lease and requests physical Pivot; unconfirmed balance cannot borrow later authority. Physical board/hips rotation and successor support determine acceptance. | Exact a235 native sampled3.313s hold, physical Pivot at701ms within unchanged thresholds, supported fakie Manual, Ollie, ascending Kickflip and landing; native compound line banks203 before OFF. P52 on7c2 verifies3.302s front-only Nose Manual, native16→17 during ascent, supported landing and336-point pre-OFF bank with complete capture. | M; preserve both completed chains; retain P48 contact qualification as a separate release gate. |
| 1 / RC5.1 general wallplants | All-category wall/floor patches span independently authenticated static bodies. Every floor center and child owner is revalidated before admission, including single-shape floors; existing holds depend on the wall. | 55,816 geometry and1,523 runtime checks pass across transformed partitions, categories, mixed owner forms, corners, obstructions and invalidation. Old source fails deleted-floor admission. Same-incarnation editor relocation has no transform stamp, including center; no universal map claim. | M; preserve static snapshot scope; native query/hold smoke at a later checkpoint, after independent offline work. |
| 2 / RC5.1 movement/rotation/camera | Auto-push, native steering, Ollie, prewind, aerial rotation and camera orbit/recenter already implemented. New camera leases reset follow heading immediately after OFF/ON or controller/native-owner changes. | 691,135 composed lifecycle checks and 2,915 camera checks pass; the new reset regression fails before correction. Native switch/revert follow and visual restoration pending. | S–M; retain continuous smoothing; native visual confirmation at a later checkpoint. |
| 2 / RC5.1 balance HUD/scoring | Native Manual episode controls HUD lifetime; native/custom trick rows and model combo calculation remain distinct. | Model/row/bank-boundary tests exist. 922 original native current-line118 moves to previous-line118. Multiplied×5/590 banking and bail remain unverified; displayed totals are separate. | M; fix visible problems from retained evidence; native bank/bail confirmation at the combined checkpoint. |
| 3 / RC5.2 native flip catalog | Existing R3 shoves/Impossible remain. R3+diagonal+singleX directly selects360 Hardflip,360 Inward Heelflip,360 Flip or Laserflip, including exact Nollie variants, before a base flip starts. Ordinary and double-X mappings remain. | 16,238 composed flip checks and141-entry Trickpedia suite pass; old registry fails direct-route regressions. Exact gestures refuse substitution. New direct bindings compile in922; native execution and ordinary Hardflip remain unresolved. | S per proven mapping; preserve this compiled catalog while RC5.1 acceptance is completed; no expansion. |
| 3 / RC5.2 grabs/ground tricks | Directional B/B,B, extended grabs, one-footers, No Comply and Boneless reuse existing native systems. Extended grabs reserve R3 only for the captured B-edge modifier; a later unrelated R3 remains native. | All 57 supported grab profiles have reachable selectors. Focused modifier ownership regressions pass; historical actor evidence does not establish exact current hold/release/stance behavior. | S–M; native hold/release smoke for representative variants; unsupported names need exact native contracts. |
| 3 / RC5.2 grinds | Bluntslide X→Y/X→X continues into Tailslide/Smith. Y→B/B→B continues into Nosegrind/Crooked. Established5-0 can now reach Noseslide/Nosebluntslide through independently completed50-50 and Nosegrind legs; one original request, fixed total deadline, exact segment and retired leases. | 48,100 composed sanitizer checks pass at30/60/120Hz; old source fails the new5-0 routes. Qualified horizontal segment≥12m does not guarantee enough remaining travel. Full native chains remain unverified. | M; preserve each completion and final actor evidence; extend only proven native routes. |
| 4 / RC5.3 Casper | Manual→Casper→Casper Flip uses one owned body/board clip; integrated drawn seed experiment defaults off. | Authoring/runtime cancellation tests; physical support, visible placement and score continuity still need exact candidate acceptance. | M; finish current entry/exit/friction before additional flatland poses. |
| 5 / RC5.3 flatland depth | Further grind depth, Railstand, Truckstand, Anti-Casper, Primo and Pogo follow Casper. Core Manual Pivot is now RC5.1. | Upstream pose/mount facilities supply visuals, not physical support or contact. | M–L; reuse owned playback and permission-gated plugin APIs; establish physical admission first. |
| 6 / RC6 environment | Shared native ownership/geometry, Level Out handoff and support-plane landing speed are retained. Exact takeoff publication confirmation now applies to short and longer gaps. | Green418 captures a two-step confirmation bypass before any plan; corrected source passes7,195 controller checks. Actual failure pair is captured; later live-pair sequencing remains conditional. Physical transfers remain unaccepted. | M–L; compile with the RC5.2 mappings, then establish native admission/handoff/support before independent landing Revert. |
| 7 / RC7+ | Specials, advanced flatland, skitching, larger combos and challenges. | Deferred behind responsive core and environment. | L; no current implementation action. |

Representative acceptance uses only the scenarios affected by a change; all eight
are consolidated at release-candidate checkpoints:

| Scenario | Required result |
| --- | --- |
| A: Immediate flip | Auto-push → Ollie → immediate X; native flip during ascent, then land. |
| B: Manual | Enter and physically maintain Manual for **at least 3 continuous seconds**, then Ollie out. |
| C: Pivot chain | Manual → RT → measured physical Pivot → valid successor balance → Ollie → Flip → land; verify stance, support, HUD and combo ownership. |
| D: Repeated flips | Rapid valid presses produce the exact double/triple actor and physical rotations. |
| E: Grind combo | Ollie → Grind → Pop-out → Flip/Grab → Manual → land. |
| F: Wallplant | Contact → planted hold → outward/upward rebound → follow-up → land; varied local geometry, category, ownership and obstruction fixtures pass offline. |
| G: Casper | Manual → Casper → Casper Flip → Manual → Ollie → land with body/board and score evidence. |
| H: Camera/rotation | Prewind → Ollie → rotation → switch landing; correct steering, camera and OFF restoration. |

Three seconds is a minimum test interval measured from qualified physical contact,
not an input-hold duration or a gameplay timeout. A balanced Manual can continue
longer. Historical two/ten-second recipes and captures remain historical; neither
defines current acceptance. Offline checks do not prove native animation or play feel.

## Experimental vert controller

The isolated vert-transfer workstream adds concave-transition takeoff recognition,
unchanged no-input flight, contextual LT/RT Level Out, and a shared destination
solver for Spine Transfer, Hip Transfer and Acid Drop. It reuses native body
ownership, the timestamped input journal, static-owner geometry, collision and
physical orientation limits. No new map IDs, native state fabrication or scoring
awards are introduced.

The `6f132763` no-input trial observed physical ramp rise, flight and return,
but qualification ended before AIR at a push-clear/contact publication gap.
The later `fbb09e16` trial isolated another rejected boundary: established
curved support at step9650, state100/mode1/contacts0xc000 and unchanged owner,
with push0→0x40. Original AIR followed; idle201 later cleared push while entering
mode2. Neither trial submitted a transfer trigger or proved native qualification.
The current source retains only bounded history across either push edge on
proven curved support, plus that exact idle-air handoff. Fresh original actor,
owner and push confirmation remains mandatory; leading-foot changes and unrelated
actors are rejected. Mismatched frames grant no input or motion authority and
cannot renew curvature, takeoff or trigger deadlines.
The recorded mode2→1/partial-contact landing boundary now also retains the
pre-contact descent witness for at most100ms. Transfer motion stops immediately;
only original supported riding contact can release a reserved landing Revert.
Original trigger deadlines remain unchanged. Stable zero-fraction local self
points may differ from ray origin; only an independently authenticated local
owner may supply an exclusion. Nonzero and nonlocal surface measurements retain
strict ray-position/normal validation. Focused sanitizer checks pass:6,812 vert,
90,117 geometry/runtime and106 contact-reader, with failing old-source regressions.
The fdf no-input trial subsequently established native flight qualification;
natural ramp return, transfer and landing Revert remain unaccepted. The integrated
follow-up retains direct AIR→riding touchdown and consecutive original/live
contact handoffs only with confirmed owner, actor and unchanged100ms history
deadlines. It grants no input or motion until correlated original observations.
Focused ASan/UBSan checks pass:6,868 vert and90,448 geometry/runtime. New native
causation and transfer behavior still require exact-candidate evidence.

Portable tests cover transformed curved ramps, independent shape owners, holes,
clearance failures, bounded momentum, trigger timing, ownership cancellation and
query-to-physics races. Native gameplay acceptance remains pending; see
[the implementation evidence](research/vert-transfer-implementation.md).
