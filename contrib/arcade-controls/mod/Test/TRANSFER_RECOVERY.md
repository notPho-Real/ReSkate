# Transfer recovery checkpoint

This branch is independent of release validation and Core's owner-playtest gate.
`vert_transfer.lua` ports the actual retained `vert_destination` function and
three-sample crest criterion. It does not enable incomplete transfer gameplay.

The native reference is compiled from `arcade_vert_air.h`, not a second formula
copied into the test. 3,600 cases cover all three categories, both travel sides,
translated geometry, independent distance/time, rising and falling velocities,
plus unavailable patches and invalid gravity/time controls. The reference builds
with `-Wall -Wextra -Werror`; the existing pinned Luau VM passes comparisons.
The new CTest target is `control_plugin_transfer`.

Live recovery is unfinished. `world.probe` explicitly omits surface normal and
native identity; `program_clearance` reports clear-path progress, not destination
support ownership. Do not wire these copied points into movement as an owned
destination. The remaining work is the generic authenticated patch/crest query
contract, full retained candidate search and its live Luau adapter, destination
alignment/landing correlation, then Windows compilation and native validation.
Use the current local surface scope, query budget, clearance ticket and single
AIR writer. No new input journal, physics callback or trajectory writer was added.
