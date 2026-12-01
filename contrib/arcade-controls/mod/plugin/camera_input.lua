-- One camera lease tied to the same original controller program. The SDK
-- rechecks this binding on camera application, independently of Lua callbacks.
local Follow=require("camera_follow")
local Orbit=require("camera_orbit")
local Input={}
Input.__index=Input
function Input.new(input,camera)
    assert(type(input.program_press)=="function" and type(camera.framing)=="function"
        and type(camera.bind_input)=="function" and type(camera.set)=="function"
        and type(camera.release)=="function" and type(camera.input_anchor)=="function",
        "input-bound camera facilities are unavailable")
    return setmetatable({input=input,camera=camera,follow=Follow.new(),
        orbit=Orbit.new(),session=nil,epoch=nil,at=nil,owned=false},Input)
end
function Input:stop()
    if self.owned then self.camera.release() end
    self.owned=false;self.session=nil;self.epoch=nil;self.at=nil
    self.follow=Follow.new();self.orbit:reset()
end
function Input:poll(status)
    if not status or not status.enabled or not status.physics_cursor then self:stop();return false end
    local row=self.input.program_press(0)
    local sample=row and row.capture
    if not sample or not sample.known or row.observed_at<sample.at or row.observed_at-sample.at>150
        or bit32.band(sample.buttons,0x10)~=0 then self:stop();return false end
    local session,epoch=status.session,status.physics_cursor.epoch
    if not session or not epoch then self:stop();return false end
    if self.session~=session or self.epoch~=epoch then
        self:stop()
        local ok=self.camera.bind_input(session,epoch)
        if not ok then return false end
        self.owned=true;self.session,self.epoch=session,epoch
    end
    if self.at and row.observed_at<self.at then self:stop();return false end
    local dt=if self.at then math.min(row.observed_at-self.at,100)/1000 else 0
    local root,profile=self.camera.input_anchor(),self.camera.framing()
    local follow,target=self.follow:update(root,profile,dt,self.at==nil)
    if not follow then self:stop();return false end
    local matrix=self.orbit:update(follow,target,sample.right_x/32767,sample.right_y/32767,dt)
    if not matrix then self:stop();return false end
    self.at=row.observed_at
    local ok=self.camera.set(vector.create(matrix[13],matrix[14],matrix[15]),
        vector.create(-matrix[9],-matrix[10],-matrix[11]),vector.create(matrix[5],matrix[6],matrix[7]),profile.fov)
    if not ok then self:stop();return false end
    return true
end
return Input
