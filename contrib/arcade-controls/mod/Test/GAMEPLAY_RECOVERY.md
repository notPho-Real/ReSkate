# Gameplay vocabulary recovery

Run `vocabulary.py --luau-runner <existing VM> --output <directory>` to execute
the production plugin's rule constructor and compare its results with the retained
registry and SDK catalogs. The JSON distinguishes presentation, semantic bindings,
installed rules and available native identities. None is native acceptance.

At Core `9ed26690`, the plugin installs 66 rules, selecting 8 base flip identities
and 8 of 57 supported native grab profiles. The retained registry has 141 entries.
Scripted Manual/Pivot/Revert/Level Out/Wallplant/Casper adapters sit outside these
declarative rules and must not be classified missing from the rule count alone.

The narrow SDK patch exposes eight additional retained ordinary/Nollie pairs:
360 Shove-It 10/28, 360 Hardflip 15/26, 360 Inward Heelflip 12/30, 360 Flip 11/29,
Laserflip 14/27, FS Pop Shove-It 7/22, FS 360 Pop Shove-It 13/25 and Front Foot
Impossible 37/39. All pass through the existing native actor admission and
delivery service. Tests exercise both identities at 30/60/120 Hz, action
publication loss, native service unavailability, owner replacement, held-edge
non-replay and unload. These are SDK recovery, not new fixed-layout controls.
The original layout remains unchanged until its exact modifier policy is connected.

## Remaining supported vocabulary and transitions

* Retained Menu+direction+X selects the extended flip actor directly. The current
  rule schema has no original-terminal held-modifier qualification. A recent
  Menu press sequence would not preserve a previously held Menu and would allow
  a released modifier; it is not an equivalent implementation.
* Additional grab profiles already exist in `Engine/Game/Skater/grab_catalog.h`.
  Repeated B selection and selected-grab Menu policy are absent from the fixed
  plugin. Adding a B-release-B rule does not recover repeated grabs: the first
  request already consumes its B edge, and the sequence matcher rejects consumed
  prefixes. The retained native grab service has parent/continuation ownership;
  connect that contract before exposing the existing repeat binding.
* The 26 existing fingerflip identities use native grab-parent ownership and
  authored stick playback. `native_grab::fingerflip` is not connected to the
  standalone input API. A generic flip request during a grab is not a substitute.
* No Comply, Boneless, ground hand grabs and Coffin retain original native
  prerequisites/actuators in the C++ paths. The standalone Action set has no
  matching contract; copying only their requested buttons would omit those proofs.
* Only neutral/nose/tail rail input methods are installed. The larger named
  grind selection/change table is presentation/semantic policy, not evidence
  that every named rail trick is delivered by those three methods.
* LB+RB mount/dismount is recovered through two existing journal sequences.
  The retained dispatcher recognizes overlapping original edges within 400 ms;
  its accepted command starts a separate 120 ms native Y pulse. The direct
  `BoardChord` helper also has a 120 ms pairing window, but that is not the
  dispatcher recognition deadline. Both share the extracted pulse primitive.
  Ground support or authenticated non-ragdoll, non-airborne state 504 is required.
  Recovered rules increase the installed rule count to 68. Native round-trip
  acceptance remains required; offline output is not proof of physical mounting.

## Caveman physical feasibility

The official upstream and retained source both provide native `auto_caveman`
(default true) and `expmountloco` switches in `trainer_gamestate.h`. This supports
investigating the game's running mount path, not claiming an arbitrary airborne
Caveman actuator exists. No new setting mutation or mount implementation is made.

The native mount request is known: `no_bail.cpp::hold_off_board` cancels its
authenticated request bit for a locked local skater. It is a refusal path, not
an API for fabricating a request or bypassing board ownership. The retained
board chord requests the original Y action instead. On-foot state 504 must be
distinguished from ragdoll with the existing `watched_physics_state` evidence;
`skater_state.h` also pins the offboard in-air and ragdoll observations.

`reskate.board.mount` cannot supply Caveman: `skater_animation.cpp::on_board_render`
places the rendered board while its physical bodies continue separately.
Teleport arrival-equipment preference likewise grants no mount or physical flight.

The smallest next experiment after restoring the existing board chord is a
stock running mount, then an airborne mount attempt, with the same local owner,
native offboard/board states, board-body association and physical velocity sampled
through the transition. Require a non-ragdoll on-foot interval, actual board
adoption, supported wheel landing and return to ordinary skating. Reject a pose,
HUD label, teleport, changed owner or board-lock bypass as proof. Core alone
schedules that observation; no hardware was used by this audit.
