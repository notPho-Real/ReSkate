local function frame(at,air,owner)
    return {valid=true,owner_episode=owner or "7",contact_revision="8",action_revision="9",
        step="10",sampled_at=at,airborne=air or false,rail_family=false,
        airborne_episode=if air then "2" else "0",air_departure="0",
        state=if air then 201 else 100,mode=if air then 2 else 1}
end
local receipt, claims, allow = nil, 0, true
local function read(control,sequence)
    assert(control == 16)
    if not receipt then return nil end
    if type(sequence) == "table" then
        local after = sequence.after
        local current = receipt.sequence
        if current == "0" or #current < #after or (#current == #after and current <= after) then return nil end
        return receipt
    end
    if sequence then
        claims += 1
        assert(sequence == receipt.sequence)
        if not allow then return nil end
        receipt.claimed = true
    end
    return receipt
end
local input = SetupInput.new(read)
local function baseline(at)
    receipt={sequence="0",cursor="0",at=0,release_sequence="0",release_at=0,observed_at=at,
        origin=frame(at),current=frame(at),claimed=false,released=false}
end
local function press(at,sequence,air)
    receipt={sequence=sequence,cursor=sequence,at=at,release_sequence="0",release_at=0,observed_at=at,
        origin=frame(at,air),current=frame(at,air),claimed=false,released=false}
end
local function advance(at)
    receipt.observed_at=at;receipt.current=frame(at,receipt.current.airborne)
end
assert(input:poll(false) == "unknown")
baseline(100)
assert(input:poll(false) == "normal" and claims == 0, "subscription creates no physical press")
press(110,"9007199254740993")
assert(input:poll(true) == "nollie" and claims == 1)
advance(120);receipt.released=true;receipt.release_at=118;receipt.release_sequence="9007199254740994"
assert(input:poll(true) == "nollie" and claims == 1, "tap identity survives A charge and LT release")
press(200,"9007199254740995")
assert(input:poll(true) == "normal", "a quick second setup press retains existing toggle behavior")
advance(400)
assert(input:poll(true) == "pressure", "long hold uses original physical press time")
advance(410);receipt.released=true;receipt.release_at=409;receipt.release_sequence="9007199254740996"
assert(input:poll(false) == "nollie", "hold release restores remembered setup without a jump")
input:reset();baseline(500);input:poll(false)
press(510,"9007199254740997",true)
local count=claims
input:poll(false)
advance(530);receipt.current=frame(530)
assert(input:poll(false) == "normal" and claims == count, "airborne trigger cannot become delayed ground setup")
input:reset();baseline(600);input:poll(false);press(610,"9007199254740998");allow=false
assert(input:poll(true) == "normal", "a competing native owner cannot be bypassed with a fabricated setup receipt")
allow=true;input:reset();baseline(700);input:poll(false);press(710,"9007199254740999")
input:poll(true);advance(720);receipt.current=frame(720,false,"11")
assert(input:poll(false) == "normal", "owner replacement clears prior setup")
receipt=nil
assert(input:poll(true) == "unknown", "unload and capture loss clear selection")
print("Original LT claim, setup lifetime and contextual ownership checks passed")

-- Both taps occurred before the next Luau callback; the native journal returns
-- them in original order with their original releases.
local first={sequence="11",cursor="11",at=810,release_sequence="12",release_at=812,
    observed_at=830,origin=frame(810),current=frame(830),released=true,claimed=false}
local second={sequence="13",cursor="13",at=820,release_sequence="14",release_at=822,
    observed_at=830,origin=frame(820),current=frame(830),released=true,claimed=false}
local queue={}
local current={sequence="0",cursor="10",at=0,observed_at=800,origin=frame(800),current=frame(800)}
local ordered=SetupInput.new(function(_, query)
    if type(query) == "table" then
        for _, row in queue do if tonumber(row.sequence)>tonumber(query.after) then return row end end
        return nil
    end
    if query then
        for _, row in queue do if row.sequence==query then row.claimed=true;return row end end
        return nil
    end
    return current
end)
assert(ordered:poll(false)=="normal")
queue={first,second};current=second
assert(ordered:poll(false)=="normal" and first.claimed and second.claimed,
    "two tap toggles are delivered independently between Lua polls")
assert(ordered:poll(true)=="normal", "caught-up polling cannot replay a tap")
queue={{sequence="0",cursor="30",lost=true,observed_at=840,origin=frame(840),current=frame(840)}}
-- Return the explicit loss receipt, independent of the filtered control's tail.
local loss=SetupInput.new(function(_, query)
    if type(query)=="table" then return queue[1] end
    return current
end)
loss:poll(false)
assert(loss:poll(false)=="normal" and loss.cursor=="30", "overflow resets setup without inventing taps")
print("Ordered quick-tap and explicit history-loss checks passed")

for _, hz in {30,60,120} do
    local origin=1000
    local next_poll=origin+1000/hz
    local rows={}
    local tail={sequence="0",cursor="0",observed_at=origin,origin=frame(origin),current=frame(origin)}
    local policy=SetupInput.new(function(_, query)
        if type(query)=="table" then
            for _, row in rows do if tonumber(row.sequence)>tonumber(query.after) then return row end end
            return nil
        end
        if query then
            for _, row in rows do if row.sequence==query then row.claimed=true;return row end end
            return nil
        end
        return tail
    end)
    assert(policy:poll(false)=="normal")
    for index=1,2 do
        local at=origin+index
        local seq=tostring(index*2-1)
        table.insert(rows,{sequence=seq,cursor=seq,at=at,release_sequence=tostring(index*2),
            release_at=at+0.5,observed_at=next_poll,origin=frame(at),current=frame(next_poll),
            released=true,claimed=false})
    end
    tail=rows[2]
    assert(policy:poll(true)=="normal" and rows[1].claimed and rows[2].claimed,
        "script cadence must not merge original taps")
end
print("30/60/120 Hz Lua callback quick-tap checks passed")

input:reset();baseline(1500);input:poll(false);press(1510,"9007199254741001")
receipt.claimed=true
local foreign_claims=claims
assert(input:poll(true)=="normal" and claims==foreign_claims,
    "another contextual action's LT claim does not belong to setup")
advance(1800)
assert(input:poll(true)=="normal","foreign held LT does not become Pressure")

input:reset();press(1900,"9007199254741003")
local startup_claims=claims
assert(input:poll(false)=="normal")
advance(1910)
assert(input:poll(true)=="normal" and claims==startup_claims and not receipt.claimed,
    "a held LT from before subscription never becomes a fresh setup on the next poll")
