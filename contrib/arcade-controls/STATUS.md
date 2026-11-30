# Arcade Controls integration status

Updated 2026-11-29. Alternative control and gameplay system for ReSkate.
This integration branch is experimental; it is not an owner-ready plugin package.

## Preserved native baseline

Core source: `7c2cd2576b468baa6110f87058108fcf71fe6a6a`.
Published evidence: `cc5440630c53138593ab90fd414a2deb52c59fa8`.
Recovery tag: `arcade-controls-core-p50-p51-7c2cd257` (never move).
A verified self-contained recovery bundle and all native rollback artifacts are retained separately.

DLL SHA-256: `02a21a49615e4f8c790b655ac002b35158df9331ddf5b3da220a8a2163fd26d6`.
Full CI: [46325044244](https://github.com/notPho-Real/ReSkate/actions/runs/46325044244).
Installer artifact: `15336054471`; archive SHA-256:
`75081eaaa7203fc8c377b7ed5d2c3c68a9c680b4fafe9d461faadf97b8795090`.

[Native status](../arcade-mode/ENGINEERING_STATUS.md) and
[trial inventory](../arcade-mode/NATIVE_TRIALS.json) retain exact results through P52 and Switch S06.
P50/P51 accepted the full physical vert → landing Revert → Manual → ascending
Kickflip → supported landing → native bank, with complete capture, on the same DLL.
Manual durations: 3.410/3.408 seconds; native banks: 412/426 before OFF.
P52 additionally demonstrated 3.302 seconds of physical Nose Manual, Nollie
Kickflip ascent and a 336-point pre-OFF bank. These are inherited baseline results,
not native acceptance of this integration.

P48 remains a contrary mixed-truck contact observation. Its observer stopped the
trial, so natural persistence/recovery is unknown. No causal actuator defect or
observer artifact has been established. The landing-publication fallback is
replay-tested; accepted native trials did not demonstrate that exact fallback
branch. Neither limitation invalidates the observed P50/P51 transactions.
Do not repeat them on an unchanged DLL without a new reason.

## Upstream synchronization

Official main authenticated through Git and the official repository API:
`086fb03ea3ffe416f858fe48c34fcf4bb7aab6aa`.
Latest published stable release is separately `20261116`, commit
`8e4aefca153ce9cb622074ae4de05f81fa71d09c`.
These are different sources. The upstream commit is not signed.

Fork main was synchronized by merge `df8e6533b053ae16f6fa49389e58a19eca6edce8`;
its tree exactly equals official main. No history was rewritten.
The accepted updater and Core development branch remain unchanged.

Integration retains upstream descriptor discovery and bounded per-level retries.
Core's authenticated Boolean asset defaults remain available only through descriptors
listed by the active graph; globally discovered unbound descriptors remain unavailable.
Both upstream boxed-asset and Core asset-import/scoring tests remain registered.
Supported executable remains build 20260929.

## Current gates and next action

- Merge source validation: conflict markers and whitespace checked.
- Offline clang++ checks passed: orientation 268, vert 10,696, trigger dispatch 96,
  Manual step 13,560, and native score progress/settlement regression.
  These do not establish native gameplay or Windows compatibility.
- Integrated Windows compile, plugin tests, packaging: running
  [46359570651](https://github.com/notPho-Real/ReSkate/actions/runs/46359570651),
  exact source `d89d1ab17ca5d8c427f33d4d31d72de72c828ab6`.
- Exact integrated DLL native regressions: pending build; no inherited claim.
- [Capability audit and proposed boundary](CAPABILITIES.md): complete initial inventory
  of 823 changed paths; [reviewable PR groups](PR_SERIES.md) prepared, not submitted.
  Substantial deterministic-session migration awaits architectural review.
- Separate installable Arcade Controls plugin: not yet implemented.
- Ground RT Switch: deferred from initial POC; independent engineer owns it.
  POC preparation disables the unverified native predicate actuator, so it cannot
  install its hook or reserve neutral controls. Original ground RT is consumed;
  Manual Pivot and qualified landing Revert retain their existing routing.
  The 14,255-check input-session regression passes, including unavailable-adapter
  and held-trigger no-replay cases at 30/60/120 Hz representative intervals.
- POC preparation also names both control-menu toggles and experimental installer dialogs
  Arcade Controls and fixes
  candidate metadata to identify current upstream. Historical metadata remains at
  the immutable published Core reference. Installer receipt names, backup paths and the accepted channel URL remain unchanged.
  The 15 focused installer/update/rollback tests pass.
  These edits await their compiled candidate.
- Native stance interpretation after ordinary rotations, landings and Reverts,
  controller restoration and plugin lifecycle remain POC gates.

First build the integrated baseline. Then reuse existing permission-gated APIs,
identify narrow deterministic native gaps, and prepare the plugin migration
proposal before any substantial new subsystem. Historical SDK-bound gameplay
is preserved here for integration comparison, not proposed wholesale upstream.
No upstream PR is submitted or authorized by this document.
