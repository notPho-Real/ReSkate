-- Digital balance policy. The native input journal already normalized these
-- controls, including diagonal components and D-pad priority. This module
-- creates no input edges and grants no native balance admission.
local Control={}
Control.__index=Control
local function empty() return {amount=0,held=false,released=false,elapsed_ms=1000} end
function Control.new()
    local self=setmetatable({},Control)
    self:reset()
    return self
end
function Control:reset()
    self.manual,self.released=false,false
    self.control=empty()
end
function Control:begin(at)
    if not self.manual then
        self.manual,self.began,self.last,self.released=true,at,at,false
        self.control=empty()
    end
end
function Control:poll(at,lean,positive,negative,available)
    self.control=empty()
    if lean~=lean or math.abs(lean)==math.huge or (self.manual and at<self.last) then
        self.manual,self.released=false,false
        return 0
    end
    if not available then
        if self.manual then
            self.last=at
            self.control={amount=0,held=false,released=self.released,elapsed_ms=at-self.began}
        end
        return 0
    end
    local correction=if positive then 1 elseif negative then -1 else 0
    self:begin(at)
    self.last=at
    local elapsed=at-self.began
    if correction==0 or elapsed>0 then self.released=true end
    self.control={amount=correction,held=correction~=0,released=self.released,elapsed_ms=elapsed}
    if not self.released or (elapsed<1000 and correction*lean>0) then return 0 end
    return correction
end
function Control:sample(row,lean)
    local input=row.input
    local controls=input.controls
    local available=input.known and controls and controls.available and
        input.at<=row.at and row.at-input.at<=150
    local bits=if controls then controls.buttons else 0
    self:begin(row.at)
    local correction=self:poll(row.at,lean,bit32.band(bits,1)~=0,bit32.band(bits,2)~=0,available)
    return self.control,correction
end
return Control
