-- Gameplay policy only. A fresh native admission receipt supplies permitted;
-- this module cannot claim a controller or establish physical riding support.
-- The native engine owns acceleration cadence and top speed.
local Push = {}
Push.__index = Push
function Push:reset()
    self.armed, self.sampled, self.movement = false, false, false
    self.previous_time = 0
end
function Push.new()
    local self = setmetatable({}, Push)
    self:reset()
    return self
end
function Push:movement_intent()
    return self.armed and self.movement
end
-- Axes use the original signed 16-bit controller values, not remapped output.
function Push:poll(now, x, y, speed, gameplay, permitted)
    if not gameplay or (self.sampled and now < self.previous_time) then
        self:reset()
        return false
    end
    self.previous_time, self.sampled = now, true
    if math.abs(x) < 9000 and math.abs(y) < 9000 then
        self.armed, self.movement = true, false
        return false
    end
    self.movement = y >= 13000 or (math.abs(x) >= 13000 and y > -9000)
    if not self.armed or not self.movement then return false end
    return permitted and speed == speed and math.abs(speed) ~= math.huge and speed >= 0
end
return Push
