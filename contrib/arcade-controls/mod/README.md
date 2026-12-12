# Arcade Controls

Arcade Controls is an alternative controller and gameplay system for ReSkate,
packaged as a standalone Luau plugin. It provides one fixed Steam Deck layout.

**Owner-rejected candidate under repair; diagnostic build.** Wallplants and Casper
are included. Current native results, exact builds and scoped acceptance
are recorded in the [engineering status](https://github.com/notPho-Real/ReSkate/blob/arcade-controls-luau/contrib/arcade-controls/STATUS.md).

## Install

Use Skate build **20260929** and the matching experimental ReSkate runtime
supplied with this package. The plugin requires APIs that may not be present in
the accepted ReSkate release. Do not update the game executable.

1. Close Skate and the launcher. Install the matching experimental runtime using
   its supplied installer and retain its rollback backup.
2. Extract the ZIP so that `Mods/arcade-controls/reskate-plugin.json` exists
   inside the ReSkate installation. Avoid an extra nested `arcade-controls` folder.
3. Launch ReSkate, open **PLUGINS**, and approve Arcade Controls' permissions.
4. Open its page, select **Enable**, then close the menu.

The plugin starts OFF and uses the primary controller (slot 0). Keep the
historical C++ Arcade implementation OFF; do not run both control owners.

## Fixed controls

| Input | Action |
| --- | --- |
| Left stick | Steer while automatic pushing maintains speed. |
| Hold A, release A | Crouch and Ollie. |
| Tap LT, then A | Select Nollie setup, then charge and release the jump. |
| Hold LT | Select Pressure setup; native execution is currently unavailable. |
| X in the air | Flip; direction and repeated presses select supported variants. |
| Hold B in the air | Grab; release B to let go. |
| Y near a rail | Enter an eligible grind or slide. |
| Up then Down | Manual; reverse the sequence for Nose Manual. |
| RT during a Manual | Physical Pivot while balancing. |
| A again beside a wall in flight | Wallplant, brief planted hold and rebound. |
| X then Y during a Manual | Enter Casper; repeat to return to Manual. |
| X then X during Casper | Casper Flip and balance continuation. |
| LT / RT during Casper | Rotate while balancing. |
| RT while riding on both trucks | Ground Revert. |
| Fresh LT / RT during eligible vert flight | Level Out. |
| RT while riding on both trucks | Ground Revert. |
| Fresh LT / RT during a qualified vert landing | Landing Revert. |
| LB / RB | Ground prewind and airborne rotation. |
| Right stick | Camera orbit and follow adjustment. |

LT alone never launches a jump. A held trigger is not replayed as a fresh
flight, landing or ground command.

Manuals may continue as long as balance is maintained. Three seconds is the
acceptance-test minimum, not a gameplay timeout.

The plugin page contains the control guide and searchable Trickpedia. Catalog
entries describe the available vocabulary; listing an entry does not prove
native execution of every variant.

## Disable and restore

Select **Disable** to release gameplay input and camera ownership. Focus or
controller-owner loss, map changes and plugin unload stop the active control
session; enable it explicitly again when ready to skate.

To remove the experiment, close the game and launcher, remove the
`Mods/arcade-controls` folder, and use the supplied runtime installer's restore
operation. Keep the rollback backup until restoration is complete. This package
does not publish to the accepted updater channel.

## Known limits

- Direct ground RT Switch is deferred. Normal native stance changes remain
  distinct from that missing command.
- Pressure setup is recognized, but unsupported native Pressure execution is
  refused rather than replaced with an unrelated jump or flip.
- Optional catalog variants are not all native-verified.
- Custom Casper presentation points are separate from authoritative native
  combo banking.
- Full transfers are outside this release gate.
- Level Out has attributable native submission and supported-return evidence;
  a horizontal final board pose and final actuator completion are not claimed.
- Grind continuation covers traversal, pop, ascending Flip and supported landing;
  a direct grind-to-Manual transition is not claimed.
- Native checks cover both shoulder half-turns and repeatable compound lines.
  Optional variants remain subject to owner playtesting.

Permissions cover menus/HUD, controller capture and replacement, bounded skater
control and animation, physical observations, world queries and camera control.
The package contains no extracted game assets, native addresses or private
development captures.

GPL-3.0; see [LICENSE](LICENSE).

## Report a gameplay fault

Map Steam Deck **L5** to keyboard **F8** in Steam Input. After a fault, press L5 once;
the toast confirms the saved incident. The plugin page also has **Save recent
diagnostic (L5 / F8)**. The recorder continues while gameplay controls are OFF as
long as the plugin host remains loaded. Control-stop automatically saves too.

Schema 3 stores known controller events as arrays in `input_columns` order.
Bit zero corresponds to the first entry in `button_order`. Unrecognized events
stay objects. Pivot status changes get priority during file-size trimming.
`offboard_event.raw_kind` (under `value`) preserves suspected duplicate callbacks
within 150 ms of a confirmed offboard fall. Missing names remain unassigned.

Reports contain bounded recent original controller history, native state/contact
observations, Wallplant decisions and balance/HUD state. Up to eight files are kept
in this plugin's private `diagnostics` folder; older slots are replaced. They are not
uploaded automatically. Approve the plugin's added file-storage permission when prompted.
Post-bail recovery waits for a stable grounded rider and released controls; it never
reuses held inputs or overrides an intentional Disable or map/owner change.
