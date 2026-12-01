-- Gameplay balance dynamics ported from the retained controller. Call once
-- for each original admitted physics interval, never once per client tick.
-- This policy cannot admit contact, own native support, or award a score.
local Balance = {}
Balance.__index = Balance
local scratch=buffer.create(4)
local function f(value)
    buffer.writef32(scratch,0,value)
    return buffer.readf32(scratch,0)
end
local function finite(value)
    return type(value)=="number" and value==value and math.abs(value)~=math.huge
end
local function sign(value) return if value<0 then -1 else 1 end
local function copysign(value,source)
    return if source<0 or (source==0 and 1/source<0) then -math.abs(value) else math.abs(value)
end
local defaults=table.freeze({cheese=700,cheese_frames=100,gravity=f(.008),
    instability_rate=f(.07),instability_base=1,minimum_speed=5,random_speed=20,
    repeat_minimum=1,repeat_multiplier=f(.25),lean_repeat_multiplier=f(.8),
    correction_acceleration=3,endpoint=4000})
local function result(valid,active,position,velocity,elapsed,pressure,exit,correction)
    return {valid=valid,active=active,position=position or 0,velocity=velocity or 0,
        elapsed=elapsed or 0,repeat_pressure=pressure or 0,exit=exit or "none",
        applied_correction=correction or 0}
end
function Balance.new(parameters,seed)
    local p={}
    for key,value in defaults do
        local chosen=if parameters then parameters[key] else value
        assert(finite(chosen),"finite balance parameter required: "..key)
        p[key]=f(chosen)
        assert(finite(p[key]),"binary32 balance parameter required: "..key)
    end
    assert(p.random_speed>=0 and p.random_speed<4294967296,"bounded nonnegative drift required")
    seed=seed or 1
    assert(finite(seed) and seed%1==0 and seed>=0 and seed<=4294967295,"uint32 seed required")
    local self=setmetatable({parameters=table.freeze(p),random=seed,
        random_factor=314159265,random_offset=178453311,nose=false},Balance)
    self:reset()
    return self
end
function Balance:reset()
    self.lean,self.speed,self.time,self.pressure,self.section=0,0,0,0,0
    self.active,self.closed=false,false
end
function Balance:stop()
    self.active,self.closed,self.section=false,false,0
end
function Balance:display_limit() return f(self.parameters.endpoint/4096) end
function Balance:adjust(a)
    if not self.active or self.closed then return false end
    for _,name in {"time_multiplier","time_add_seconds","lean_multiplier","lean_add_signed",
        "speed_multiplier","speed_add_signed"} do
        if not finite(a[name]) then return false end
    end
    local time=f(self.time*f(a.time_multiplier))
    local lean=f(self.lean*f(a.lean_multiplier))
    local speed=f(self.speed*f(a.speed_multiplier))
    local t=f(time+f(a.time_add_seconds))
    local l=f(lean+f(f(a.lean_add_signed)*sign(lean)))
    local s=f(speed+f(f(a.speed_add_signed)*sign(speed)))
    for _,v in {time,lean,speed,t,l,s} do if not finite(v) then return false end end
    self.time,self.lean,self.speed=math.max(0,t),l,s
    return true
end
function Balance:transfer(nose)
    if self.active and not self.closed then self.nose=nose end
end
function Balance:snapshot()
    return result(true,self.active,math.clamp(f(self.lean/4096),-1,1),
        f(self.speed/4096),self.time,self.pressure)
end
function Balance:begin(nose)
    if self.closed then return false end
    if self.active and self.nose==nose then return true end
    local p=self.parameters
    if not (p.endpoint>0 and p.cheese_frames>0) then return false end
    if self.speed~=0 then
        self.speed=copysign(math.max(math.abs(f(self.speed*p.repeat_multiplier)),p.repeat_minimum),self.speed)
    else
        self.speed=if nose then -p.repeat_minimum else p.repeat_minimum
    end
    self.lean=f(f(self.lean*p.lean_repeat_multiplier)+f(self.pressure*sign(self.lean)))
    if math.abs(self.lean)>p.endpoint then
        self.lean=copysign(f(p.endpoint*f(.9)),self.speed)
        self.speed=copysign(p.endpoint,self.speed)
    end
    self.pressure,self.section,self.nose,self.active=p.cheese,0,nose,true
    return true
end
function Balance:draw(bound)
    -- Low 32 bits of a uint32 product, without losing bits in Lua's double.
    local lo=bit32.band(self.random,65535)
    local hi=bit32.rshift(self.random,16)
    self.random=(lo*self.random_factor+
        (hi*bit32.band(self.random_factor,65535)%65536)*65536+self.random_offset)%4294967296
    self.random_factor=(bit32.bxor(self.random_factor,self.random)+
        bit32.arshift(self.random,4))%4294967296
    self.random_offset=(self.random_offset+bit32.arshift(self.random,3)-0x10101010)%4294967296
    return math.floor(bit32.band(self.random,65535)*bound/65536)
end
function Balance:sample(dt,control)
    dt=f(dt)
    local amount=f(control.amount)
    if not finite(dt) or dt<=0 or dt>.25 or not finite(amount) then
        self:stop()
        return result(false,false)
    end
    local p=self.parameters
    if not self.active then return result(true,false) end
    local frames=f(dt*60)
    self.time,self.section=f(self.time+dt),f(self.section+dt)
    if self.pressure>f(.01) then
        self.pressure=math.max(0,f(self.pressure-f(f(p.cheese/p.cheese_frames)*frames)))
    end
    local instability=f(p.instability_base+f(self.time*p.instability_rate))
    self.lean=f(self.lean+f(f(f(f(self.lean*p.gravity)*instability)*dt)*60))
    self.lean=f(self.lean+f(f(f(self.speed*instability)*dt)*60))
    local correction=0
    if control.held and control.released then
        local suppressed=control.elapsed_ms<1000 and f(amount*self.lean)>0
        if not suppressed then
            correction=math.clamp(amount,-1,1)
            self.speed=f(self.speed+f(f(p.correction_acceleration*frames)*correction))
        end
    elseif math.abs(self.speed)<p.minimum_speed then
        local bound=bit32.bor(p.random_speed,1)
        self.speed=f(self:draw(bound)*sign(self.speed))
    else
        self.speed=f(self.speed+f(f(self:draw(50)/100)*sign(self.speed)))
    end
    local exit="none"
    if math.abs(self.lean)>p.endpoint then
        local safe=if self.nose then self.lean<0 else self.lean>0
        exit=if safe then "putdown" else "bail"
        self.active,self.closed=false,true
    end
    return result(true,self.active,math.clamp(f(self.lean/4096),-1,1),
        f(self.speed/4096),self.time,self.pressure,exit,correction)
end
return Balance
