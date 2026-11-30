# Original controller history

`reskate.input.history(controller?, cursor?)` requires the existing `input`
permission. Controller defaults to 0; 0–3 and `"playstation"` are accepted.
This is read-only observation. A cursor cannot claim an input, reserve a native
actor, change physics or replace a controller.

The first call returns a baseline without edges. Retain its cursor and pass it
on the next call. The response has:

- `status`: `baseline`, `ready`, `reset`, `ahead`, or `unavailable`.
- `cursor`: an opaque string, present when there is a current physical sample.
- `current`, `sampled_at_ms`: latest physical state and original poll time.
- `events`: up to 64 ordered changes, each with `at_ms`, opaque string
  `sequence`, and `pad` in the same normalized layout as `input.gamepad()`.
- `lost`: changes overwritten before the supplied cursor.

There are at most 256 changes per route. Unchanged polls add no event. Captures
come from the outer game input read before replacement, filtering and masking;
plugin snapshot reads do not manufacture history. Timestamps use the monotonic
millisecond clock at that physical observation, not the later script callback.

On reset, loss or unavailable input, discard unfinished gestures and obtain a
fresh baseline. Do not turn a held baseline into a press. Focus/menu withdrawal,
disconnect, clock rollback and a polling gap over 250 ms invalidate continuity.
A fresh subscription starts at the tail; it cannot replay earlier gameplay.
A cursor from another controller resets rather than borrowing that route's history.

`current` may be newer than a partially drained page. Process event pads in order
from the previous delivered event. Use `current` to establish a new baseline only.
Drain a bounded number of pages per callback. String identities avoid rounding
64-bit sequence numbers in Luau.

This API does **not** supply a rider generation, contact episode, contextual
consumption or action-completion evidence. Those remain separate native admission
requirements; reading a trigger here does not authorize executing it after landing.
No Lua callback runs on a controller or physics thread.

## Minimal read-only example

```lua
local cursor
reskate.on("tick", function()
    local page = reskate.input.history(0, cursor)
    if page.status == "unavailable" then cursor = nil; return end
    if page.status ~= "ready" or page.lost ~= 0 then
        local baseline = reskate.input.history(0)
        cursor = baseline.cursor
        return
    end
    for _, event in page.events do
        -- Inspect original time/state; this example requests no gameplay action.
        reskate.log(event.sequence .. " at " .. tostring(event.at_ms))
    end
    cursor = page.cursor
end)
```

The portable history suite covers quick taps at representative callback rates,
pagination, overflow, focus changes, disconnects, stale routes and clock rollback.
The plugin-host suite includes permission denial and malformed cursor checks.
Native exact-candidate verification remains required after the gameplay migration.
