# RC5.1 Core/Vert engineering status

Current work has moved to [Arcade Controls integration](../arcade-controls/STATUS.md).
The native results below remain historical evidence. Direct ground Switch is
deferred from the initial POC; the accepted Core baseline remains preserved.

Updated November 29, 2026 (Pacific), through P52 gameplay and the S06 export.
Branch: `arcade-stage-rc51-core-20261122`. Supported game: **20260929**.
This is the current acceptance record; older roadmap checkpoints are historical.

**P50/P51 are accepted repeatability evidence. Freeze their gameplay implementation.**
Both reproduce genuine vert → physical landing Revert → uninterrupted Manual
for over three seconds → Ollie → ascending native Kickflip → supported landing
→ authoritative native whole-line bank before OFF, with lossless controller capture.
P51 uses a 25 cm lateral approach offset. Do not repeat or reopen these gates
without new evidence. This does **not** declare the integrated release owner-ready:
P48 contact qualification, independent Switch integration and the final integrated
core regression remain open.

## Exact compiled candidate

| Item | Identity / result |
| --- | --- |
| Gameplay source | `7c2cd2576b468baa6110f87058108fcf71fe6a6a` |
| ReSkate.dll SHA-256 | `02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6` |
| DLL size | 46,969,344 bytes |
| Full CI | [46325044244](https://github.com/notPho-Real/ReSkate/actions/runs/46325044244), success; 149 Windows preflight and 137 integration tests |
| Experimental installer artifact | `15336054471`; archive SHA-256 `75081eaaa7203fc8c377b7ed5d2c3c68a9c680b4fafe9d461faadf97b8795090` |
| Current installation | Same source/DLL verified after S06; game closed, lease revoked, all 188 rollback snapshots, stock backup and score pack preserved |

Subsequent Core commits update evidence only. Their Git HEAD must not be presented
as the DLL's compiled source. No accepted updater, public release or upstream
repository was changed. Private artifacts remain on the external SSD outside Git.

## Current-candidate native results

All rows below use the exact candidate above. Contact thresholds are unchanged.
Capture counts mean retained/expected; zero drops alone does not prove all
required sources were present. Rotation reports independent board/hips angles.

| Trial | Native result | Capture / bank | Acceptance |
| --- | --- | --- | --- |
| P44 | Revert 171.62°/160.56°; seamless Manual 3.468 s; ascending actor 2; supported landing | 4,799/4,799, complete; 426 points, 40 pre-OFF observations | Full physical/scoring evidence; later cleanup diagnostic-budget failure retained |
| P45 | Front-wheel contact after return; input gate blocked 70.26 ms on a score-tree read | 3,046/3,046, required-source completeness false | Failed; demonstrated runner delay corrected without rebuilding gameplay |
| P46s reference / reference2 | Stock reference variants; first run has observer/cleanup failure | 892/892 and 2,401/2,401; completeness false | Diagnostic controls only |
| P46s flat / steering | Stock Manual controls; initial settling contact followed by 4.827 s rear-only support in flat control | 2,401/2,401 each; completeness false | Not a matched fakie-to-normal Revert control; no threshold relaxation |
| P47c | Revert 171.85°/159.12°; seamless Manual 3.409 s; ascending actor 2; supported landing | 4,771/4,771, complete; 421 points, 40 pre-OFF observations | Accepted complete transaction; OFF/close completed |
| P48 | Front wheel 1 plus rear wheels 2/3 observed 97.58 ms after sampled return to native 100 | 2,787/2,787, complete; collector stopped before continuation/bank | Failed physical gate; cause and natural duration/recovery unresolved |
| P49 | Stock Revert→Manual, 4.880 s rear-only support | 2,402/2,402, zero drops but source 7 absent | Diagnostic control only; lower speed and opposite transition direction prevent matched comparison |
| P50 | Revert 174.30°/163.54°; seamless Manual 3.410 s; ascending actor 2; supported landing | 4,718/4,718, complete; 412 points, 39 pre-OFF observations | Accepted additional repeat; no contact failure; OFF/close completed |
| P51 | Offset approach; Revert 172.22°/163.00°; seamless Manual 3.408 s; ascending actor 2; supported landing | 4,796/4,796, complete; 426 points, 38 pre-OFF observations | Accepted second additional repeat; no contact failure; OFF/close completed |
| P52 | Nose Manual 3.302 s across 147 front-only observations; native Nollie 16→ascending Nollie Kickflip 17; supported landing | 4,783/4,783, complete; 336 points, 37 pre-OFF observations | Accepted separate Nose Manual regression; HUD corroborated visually; OFF/close completed |

P47c/P50/P51 confirm the `fa088ae3` native-return steering correction: neutral
returned LS with existing partial RS pressure despite the held physical entry
diagonal. The landing RT edge has one Revert consumer and is not replayed as Switch.
Native banking is read from the game's completed-line score owner, not model totals.

## Earlier trials and coordinated Switch work

The [complete retained receipt index](NATIVE_TRIALS.json) records 109 trial/probe/
timeout receipts and two exports, with exact source,
DLL and receipt SHA-256 identities, reported errors and capture fields for every
indexed native trial/probe in this campaign, including unsuccessful attempts.
An empty error list, a probe or an input-delivery receipt is **not** acceptance.
P38's transport timeout is indexed separately because no complete trial receipt
was retained. Historical native evidence is not silently upgraded by later passes.

| Earlier evidence | Outcome / limitation |
| --- | --- |
| P20 | Normal OFF: 549 focused unmasked packets pass through, including LT/RT, steering and A/X; 180 OFF camera ticks, zero writes. 3,101 records retained; complete-source flag false. No direct active-actuator OFF claim. |
| P24 | Native 418-point pre-OFF whole-line bank; 3.398 s Manual and ascending Kickflip. Thirteen intervening four-wheel samples and 68 dropped records prevent seamless/lossless acceptance. Banking reference only. |
| P42 | `fa088ae3`: full physical sequence, 3.480 s Manual; 35 dropped records and 410-point bank first observed after OFF. Physical reference, not complete acceptance. |
| P43 | `12409147`: 3,278/3,278 complete capture; missed AIR→ground callback routes landing RT to ground Switch. Demonstrated production publication defect corrected in `7c2cd257`. |
| P46 natural / Level Out | Separate `46f15083` diagnostic candidate; one Level Out readiness refusal retained. Separate source identity; not evidence for the exact Core DLL. |
| S03/S04 | Bounded stock references for the Switch engineer; S04 retains 2,650/2,650 controller records. Mirroring commitment characterized; no forward-riding toggle accepted. Exact Core restoration verified. |
| S05/S06 | Read-only exports: 8 records/47,133 bytes, then 3 records/2,186 bytes. These are not gameplay trials. Exact Core installation and all 188 snapshots preserved; both leases revoked. |

Other historical attempts, refusals and probe results remain individually indexed;
their causal corrections are recorded in [ROADMAP.md](ROADMAP.md). Trial identifiers
are labels, not dates. Missing capture fields mean unavailable evidence, not zero
loss. The index's reported Manual duration is a raw receipt field, not a replacement
for the adjudicated physical lifetime in this status.

S03 source: `16939da7846e79d7ae737767a85f5e7269654739`, DLL SHA-256
`b469de42161193bab77711ed987a1291db6ea1cb2931c3072a36b377c8c57d70`.
S04 source: `89da8c388b600e9f247c0eccfe8ed9ad4d9905dc`, DLL SHA-256
`6d1bbdfdce9ef8aefa4468affe6810bfbd607898a522a3bd5ff059700f17426e`.
Switch remains independently owned; additional requests fit between Core sessions.

## Remaining questions: defect versus observation limit

**P48 contact:** a stable repeated read reports front and rear wheel contact while
native Manual intent remains 1 and its request mask remains rear-only. This is a
failed physical acceptance observation, not a proven instrumentation artifact.
The 3.22 ms input gate and neutral returned LS exclude the previously demonstrated
long score-read delay and steering leak in this trial. Board pitch falls after
return; successful repeats have different pitch/angular-velocity histories.
That correlation does not establish an actuator defect. The external reads are
non-atomic and do not establish contact freshness for a specific physics step.
Immediate collector termination also leaves natural duration/recovery unknown.
The corrected private observer retains follow-through while keeping the failed
row contrary and later trick gates closed. P50/P51 did not reproduce the contact;
they do not explain it. Next: qualify contact publication/lifetime against the
retained producer contract before any physics change or another targeted trial.

**Landing publication:** P43 is a demonstrated production defect. Its recorded
regression fails before the correction; 10,696 focused checks pass afterward,
including LT/RT parity, 30/60/120 Hz and invalid ownership/support rejection.
The exact compiled candidate passes the full native sequence above. However,
the specific `ARCADE VERT GROUND PUBLICATION` fallback is not observed in those
successful captures. This is branch-coverage uncertainty, not another demonstrated
gameplay failure. Do not force a missing callback, weaken admission or repeat the
accepted sequence merely to obtain that diagnostic. Any recurrence must be
compared with the existing generalized ownership/history contract.

**Release integration:** a working independently validated Switch actuator is
still unavailable. Preserve existing Ollie/Nollie, Manual→Pivot→Manual, wallplant,
Casper, camera and trick evidence. Final regressions must target integration
changes; inherited evidence is not misrepresented as new exact-candidate HIL.

**Operational blockers:** no current Core CI failure, active hardware conflict or
execution denial. The Deck is closed and available for coordinated work. The
open items above are engineering/acceptance questions, not permission requests.

Update this document and its receipt index at each meaningful native/build/handoff
checkpoint, including evidence-only commits. Do not rebuild unchanged gameplay
for status publication. Keep failed receipts and exact DLL identities intact.
