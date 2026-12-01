# Native score sequence observations

Experimental read-only client API: `reskate.score.native_sequences()`.
Requires the existing `events.tricks` permission. Permission denial occurs before
the native reader. The server/default backend and unavailable native models return
`nil`; absence is never a zero score or a successful bank.

The SDK reuses the supported build's authenticated original HUD/scoring-owner
reader under its registry lock. It does not read the plugin display-only score
line. Native pointers, asset references and arbitrary reads are not exposed.
There are no scoring, progression or entitlement writes.

## Values and lifetime

The result contains:

- `owner_epoch`, `revision`, `previous_line_revision`: exact decimal strings.
  Treat these as opaque equality tokens; do not convert them to Luau numbers.
- `sampled_at`: original client observation time in monotonic milliseconds.
- `current`, `previous`: native sequence records.
- `current_line`, `previous_line`: ordered arrays of native sequence records.

Each record contains the native `points`, `index`, `kind`, count of committed
`actions`, and whether an action is selected (`action_selected`). Native index
metadata can repeat. A selected action is not proof of execution. Points are
the native record's value, not a recalculated combo total.

The first permitted read in a client tick samples the native owner. Further reads
share that tick's immutable observation and original timestamp. The next client
tick permits another read. An invalid model, backward clock, changed native
owner or tick without any observation breaks continuity; the next valid sample
establishes a new owner epoch and revision baseline. Consumers must also track
their own missed observations, especially when another plugin is reading.

A revision changes only when the corresponding native records change.
`previous_line_revision` specifically tracks the native previous-line array.
Private native record changes can advance the revision even if public totals
look identical. Equal-looking repeated native lines may remain ambiguous.
These are observations, not guaranteed occurrence IDs or authoritative bank
callbacks. Neither the first snapshot nor a revision alone proves a new award.

## Minimal use

    -- Manifest permission: events.tricks
    local observation = reskate.score.native_sequences()
    if observation then
        -- Preserve this receipt alongside independently observed physical
        -- landing, action, ownership and score-settling evidence.
        local native_points = observation.current.points
    end

A complete combo acceptance still requires physical trick/landing evidence and
natural native settling before disabling controls. Do not sum a model, read a
lingering HUD label, or use this API's cache as invented bank completion.
