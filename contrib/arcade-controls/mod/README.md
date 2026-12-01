# Arcade Controls

Alternative control and gameplay system for ReSkate.

This package is the **presentation preview**, the first separate Luau component.
It provides searchable Trickpedia entries and the fixed controller guide using
ReSkate's existing menu API. It requests only the menu permission.

It does not enable the historical C++ gameplay mode, claim controller ownership,
or execute tricks. Gameplay-policy migration and exact-candidate native validation
remain unfinished. This is not the owner-playtest gameplay candidate.

## Install the preview

Extract the arcade-controls folder into ReSkate's Mods folder, approve its menu
permission, and open PLUGINS → Arcade Controls. Disable or remove the plugin to
remove its page. No settings, controller mappings or native game state are changed.

The 116 entries and 178 recipes come from the existing authored registry. A recipe
describes an implemented source mapping; it is not evidence that this plugin
executes the trick or that every mapping has native acceptance. Direct ground
Switch and native Pressure execution remain unavailable.

## Development

The menu, search and control guide are ordinary Luau code. No game assets, native
addresses, credentials, telemetry or local machine paths belong in the package.
Keep native execution in reusable, permission-gated SDK capabilities as they are
introduced. Keep one fixed controller scheme.

GPL-3.0; see LICENSE.

## Gameplay migration

This branch adds the input-history consumer and LT setup policy in Luau. The setup
policy passes 2,490 comparisons against the retained C++ implementation. The
full launch/balance paths are not connected to native action admission yet; this is not an owner-test
package. The owner candidate must include the actual gameplay migration proposed
for the single Arcade Controls contribution.

Named and rail-dependent trick selection now belongs to the plugin modules
`bindings.lua` and `selection.lua`. All 756 reference combinations and
invalid-input checks pass in the pinned Luau VM. The bindings contain semantic
trick keys only, with no native actor IDs or game assets. No catalog expansion.

The runtime connection remains incomplete. The new input-program interface can
claim original physical presses and request its limited native flip actions.
Owner testing still requires complete launch/balance/vert wiring, lifecycle
cleanup and exact-candidate gameplay regression on the migrated implementation.

Automatic-push selection is also ported to `push.lua`, with 1,874 comparisons
against the retained C++ policy: analog cone boundaries, 30/60/120 Hz sample
intervals, temporary native exclusions, invalid speed, and enable/menu/owner/clock
cancellation. It requests a held native push without imposing a cruise-speed cap.
Native support and exclusive controller admission remain outside the policy.
Like the setup and selection modules, it is not connected to runtime execution yet.

The native connection module now compiles the fixed X binding through the
permission-gated input-program service and preserves exact request receipts.
It stops on native cancellation and never automatically reinstalls a program
after focus/owner loss. This first connection requires a native jump already
in flight; it does not yet implement the full A/setup, direction, balance or
vert paths. The preview entrypoint and distribution remain disabled for gameplay
until those paths are connected and tested together.


LT setup is connected to the program's original press-claim interface under
input, input.write, skater.read and skater.control. Tap/hold decisions use native
press/release timestamps, exact identities and original/current context; an
airborne edge cannot become delayed ground setup. Input ownership loss resets
the policy. This connection selects Nollie/Pressure setup only; native launch
execution remains unfinished and Pressure is not replaced by another trick.

Ordered original-journal reads preserve multiple complete LT taps between Lua
callbacks. History loss resets setup explicitly; startup subscription never
claims an existing press. This uses the SDK's one journal rather than rebuilding
physical edges from a later controller sample.

This directory is the standalone mod source within the single Arcade Controls
contribution. It is not built into the SDK runtime. With
DINGOSDK_BUILD_PLUGIN_TESTS enabled, CTest runs the actual Lua modules and compares
setup, push and selection against the preserved C++ reference policies.
SOURCE.json records the independently preserved package import. Subsequent
contribution edits belong here; this is not a generated runtime dependency.
