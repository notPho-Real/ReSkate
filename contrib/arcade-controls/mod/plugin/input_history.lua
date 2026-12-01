-- Observation only. Action admission uses separate native ownership receipts.
-- Never infer a press from the first held state after focus or route replacement.
local History = {}
History.__index = History

function History.new(controller, read)
    assert(controller == "playstation" or
        (type(controller) == "number" and controller >= 0 and controller <= 3 and controller % 1 == 0))
    return setmetatable({controller = controller, read = read or reskate.input.history}, History)
end
function History:reset()
    self.cursor, self.previous = nil, nil
end
function History:poll()
    local changes = {}
    for _ = 1, 4 do
        local page = self.read(self.controller, self.cursor)
        if page.status == "unavailable" then
            self:reset()
            return {status = "unavailable", changes = {}}
        end
        if page.status ~= "ready" or page.lost ~= 0 then
            local reason = if page.lost ~= 0 then "overflow" else page.status
            -- The current state may be newer than the last retained page entry.
            -- Resubscribe at the tail; never pair that state with an old cursor.
            if page.status ~= "baseline" then page = self.read(self.controller, nil) end
            if page.status ~= "baseline" or not page.cursor or not page.current then
                self:reset()
                return {status = "unavailable", changes = {}}
            end
            self.cursor, self.previous = page.cursor, page.current
            return {status = reason, changes = {}, current = self.previous}
        end
        if not self.previous then
            self:reset()
            return {status = "reset", changes = {}}
        end
        for _, event in page.events do
            table.insert(changes, {before = self.previous, pad = event.pad,
                at_ms = event.at_ms, sequence = event.sequence})
            self.previous = event.pad
        end
        self.cursor = page.cursor
        if #page.events < 64 then
            return {status = "ready", changes = changes, current = self.previous}
        end
    end
    return {status = "ready", changes = changes, current = self.previous, more = true}
end
return History
