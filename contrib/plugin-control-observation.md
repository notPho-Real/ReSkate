# Original native control observation

`reskate.skater.control_state()` requires `skater.read`. It returns the latest
authenticated local physics observation correlated with the current native
rider, state, mode, contact bits and stance word. It returns `nil` when gameplay
input is unavailable, a required read fails, the owner changes, the client is
already in a different phase, or the observation is over 150 ms old.

This is evidence, not action authority. It does not claim controller input,
change stance, start an actor or acknowledge a completed trick. Joining an old
input-history event to a new observation cannot authorize a delayed action.

| Field | Meaning |
|---|---|
| `owner_episode` | Original native owner continuity, including interruptions and wipeouts |
| `contact_revision`, `action_revision`, `mode_revision` | Revisions from the same physics producer; not action occurrences |
| `step` | Original physics observation sequence |
| `sampled_at` | Original monotonic millisecond observation time |
| `physics_seconds` | Validated native step duration, not client callback duration |
| `state`, `mode` | Native selector state and preparation mode |
| `wheel_contacts` | Observed native mask (0x4000 / 0x8000); not proof of physical truck support |
| `airborne` | Native selector is in state 200 or 201 |
| `airborne_episode`, `air_departure` | Verified flight continuity; departure alone does not prove landing |
| `flip_wait_revision` | Continuity of the native airborne jump-to-idle wait |
| `fakie` | Corroborated orientation, omitted when unknown |
| `flip_selection` | Observed native selection, omitted when unknown; -1 means no selection |

All identity/revision fields are decimal strings to preserve exact 64-bit values
in Luau. Native pointers and raw request words are never exposed. A false fakie
value differs from unknown; an idle selection differs from a failed read.

```lua
reskate.on("tick", function()
    local observed = reskate.skater.control_state()
    if observed then
        -- Read-only instrumentation; do not use this snapshot as an action token.
        reskate.log("native step " .. observed.step .. " state " .. tostring(observed.state))
    end
end)
```

The runtime has one physics producer at the existing authenticated No Bail step
callback. Consumers copy its original frame. Session cancellation invalidates
only that consumer's view; republishing the same physical step cannot revive it.
Scene teardown invalidates the source, including reads overlapping teardown.
The observer never invokes Luau on a controller or physics thread.

The SDK tests execute the production observer with controlled process reads,
clock and callback registration. They cover authentication, replacement during
reads, invalid timesteps, scene teardown, reentrant readers and freshness.
Plugin-host tests cover permission denial before a native read, missing optional
values, and identities beyond Luau's exact numeric range.
