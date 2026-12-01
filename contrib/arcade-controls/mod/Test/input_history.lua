local checks = 0
local function check(value, why)
    checks += 1
    assert(value, why)
end
local neutral = {left_trigger = 0, buttons = {a = false}}
local held = {left_trigger = 1, buttons = {a = true}}
local function make(pages)
    local calls = {}
    local stream = History.new(0, function(controller, cursor)
        table.insert(calls, {controller = controller, cursor = cursor})
        local page = table.remove(pages, 1)
        assert(page, "unexpected read")
        return page
    end)
    return stream, calls
end
local baseline = {status = "baseline", lost = 0, cursor = "0:1:0", current = neutral, events = {}}
local stream, calls = make({baseline,
    {status = "ready", lost = 0, cursor = "0:1:2", current = neutral, events = {
        {at_ms = 1, sequence = "1", pad = held},
        {at_ms = 2, sequence = "2", pad = neutral}}},
    {status = "unavailable"},
    {status = "baseline", lost = 0, cursor = "0:2:2", current = held, events = {}}})
check(stream:poll().status == "baseline", "subscribe")
local result = stream:poll()
check(#result.changes == 2 and result.changes[1].at_ms == 1 and result.changes[2].at_ms == 2, "quick tap retained")
check(result.changes[1].before == neutral and result.changes[2].before == held, "correct physical predecessors")
check(calls[2].cursor == "0:1:0", "exact cursor")
check(stream:poll().status == "unavailable", "focus lost")
result = stream:poll()
check(result.status == "baseline" and #result.changes == 0 and result.current == held, "held reconnect is not press")
stream, calls = make({baseline,
    {status = "ready", lost = 4, cursor = "0:1:68", current = held, events = {}},
    {status = "baseline", lost = 0, cursor = "0:1:300", current = neutral, events = {}}})
stream:poll()
result = stream:poll()
check(result.status == "overflow" and #result.changes == 0, "overflow never becomes partial gesture")
check(calls[3].cursor == nil and stream.cursor == "0:1:300", "loss resumes at tail")
for _, status in {"reset", "ahead"} do
    stream = make({baseline,
        {status = status, lost = 0, cursor = "0:2:3", current = held, events = {}},
        {status = "baseline", lost = 0, cursor = "0:2:3", current = held, events = {}}})
    stream:poll()
    result = stream:poll()
    check(result.status == status and #result.changes == 0, "invalid cursor cancels history")
end
local pages = {baseline}
for page = 1, 5 do
    local events = {}
    for i = 1, 64 do
        table.insert(events, {at_ms = (page-1)*64+i, sequence = tostring((page-1)*64+i),
            pad = if i % 2 == 0 then neutral else held})
    end
    table.insert(pages, {status = "ready", lost = 0, cursor = "0:1:"..page*64, current = neutral, events = events})
end
table.insert(pages, {status = "ready", lost = 0, cursor = "0:1:320", current = neutral, events = {}})
stream = make(pages)
stream:poll()
result = stream:poll()
check(#result.changes == 256 and result.more, "one callback bounded to four pages")
result = stream:poll()
check(#result.changes == 64 and result.changes[1].sequence == "257" and not result.more, "backlog continues once")
print(checks.." history consumer checks passed")
