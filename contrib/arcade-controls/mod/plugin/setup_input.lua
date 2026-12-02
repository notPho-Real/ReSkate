-- Connect fixed LT policy to claims on the native program's original journal.
-- Selection remains separate from native launch admission.
local Setup = require("setup")
local Input = {}
local function later(a,b) return #a>#b or (#a==#b and a>b) end
Input.__index = Input

local function context(frame)
    if not frame.valid then return "unknown" end
    if frame.airborne then return "air" end
    if frame.rail_family then return "rail" end
    if (frame.state == 100 or frame.state == 103) and frame.mode <= 1 then return "ground" end
    return "unknown"
end
local function native(frame)
    return {required=true,valid=frame.valid,owner=frame.owner_episode,
        contact=frame.contact_revision,action=frame.action_revision,step=frame.step,
        sampled_at=frame.sampled_at,airborne=frame.airborne,
        episode=frame.airborne_episode,departure=frame.air_departure}
end

function Input.new(read)
    assert(type(read) == "function", "original press claims are required")
    return setmetatable({read=read,policy=Setup.new()},Input)
end
function Input:reset()
    self.policy:reset()
    self.cursor, self.activation, self.owned_sequence = nil, nil, nil
end
function Input:sample(receipt)
    local before, current = context(receipt.origin), context(receipt.current)
    if receipt.sequence ~= "0" and not receipt.claimed and self.activation and later(receipt.sequence,self.activation)
        and (before == "ground" or before == "rail") and current == before
        and receipt.origin.owner_episode == receipt.current.owner_episode
        and receipt.origin.contact_revision == receipt.current.contact_revision
        and receipt.origin.action_revision == receipt.current.action_revision then
        -- Exact sequence prevents a second press racing the read from inheriting
        -- this decision. A compiled native action may already own the edge.
        local claimed = self.read(16,receipt.sequence)
        if claimed and claimed.claimed then
            receipt=claimed
            self.owned_sequence=claimed.sequence
        end
    end
    self.policy:sample(receipt.observed_at, {
        sequence=receipt.sequence,at=receipt.at,channel=0,
        press_valid=receipt.sequence ~= "0" and receipt.origin.valid,
        owner=if receipt.claimed and receipt.sequence==self.owned_sequence then "setup" else "none",
        context=context(receipt.origin),native=native(receipt.origin),
        released=receipt.released,release_sequence=receipt.release_sequence,
        release_at=receipt.release_at,release_valid=receipt.released,
    }, {enabled=true,context=context(receipt.current),native=native(receipt.current)})
end

function Input:poll(a_held)
    local latest = self.read(16)
    if not latest then self:reset(); return "unknown" end
    if self.cursor == nil then
        -- Subscribe at the current tail; startup-held controls are not presses.
        self.cursor, self.activation = latest.cursor, latest.cursor
        self:sample({sequence="0",cursor=latest.cursor,observed_at=latest.observed_at,
            origin=latest.current,current=latest.current,claimed=false,released=false})
        return self.policy:desired(a_held)
    end
    -- The native journal holds at most 100 events. Drain original presses in
    -- order so two complete taps between client callbacks cannot collapse.
    for _ = 1, 100 do
        local receipt = self.read(16,{after=self.cursor})
        if not receipt then break end
        if receipt.lost then
            self:reset()
            self.cursor, self.activation = receipt.cursor, receipt.cursor
            self:sample(receipt)
            return self.policy:desired(a_held)
        end
        self.cursor = receipt.cursor
        self:sample(receipt)
    end
    -- The retained owned press also supplies later release and hold duration
    -- after unrelated events have left the bounded journal.
    latest = self.read(16)
    if not latest then self:reset(); return "unknown" end
    self:sample(latest)
    return self.policy:desired(a_held)
end
Input.context,Input.native=context,native
return Input
