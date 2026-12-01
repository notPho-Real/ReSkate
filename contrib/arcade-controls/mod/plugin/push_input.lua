-- Automatic-push policy uses original capture and upstream board observation.
-- The native lease supplies stock push input through the program's single
-- reserved output stream. It never accepts a speed or writes board velocity.
local Push = require("push")
local Input = {}
Input.__index = Input

function Input.new(read,hold,motion)
    assert(type(read)=="function" and type(hold)=="function" and type(motion)=="function",
        "native input ownership and board observation are required")
    return setmetatable({read=read,hold=hold,motion=motion,policy=Push.new()},Input)
end
function Input:stop()
    self.policy:reset()
    return self.hold("push",false)
end
function Input:poll()
    local receipt=self.read(12)
    local capture=receipt and receipt.capture
    if not capture or not capture.known or not capture.context.valid then
        return self:stop()
    end
    local observed=self.motion()
    local velocity=observed and observed.velocity
    local speed=if typeof(velocity)=="vector"
        then math.sqrt(velocity.x^2+velocity.y^2+velocity.z^2) else 0/0
    local desired=self.policy:poll(capture.at,capture.left_x,capture.left_y,speed,true,
        capture.push_permitted==true)
    -- A native state change can refuse after this read. That is cancellation,
    -- never permission to fall back to another writer or reacquire ownership.
    return self.hold("push",desired)
end
return Input
