-- Correlated original-physics portion of the retained vert departure policy.
-- This recognizes a flight; it grants no trigger claim or native motion lease.
-- Publication-gap repair and execution remain separate migration dependencies.
local Takeoff={}
Takeoff.__index=Takeoff
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function length(v) return f(math.sqrt(dot(v,v))) end
local function finite(v)
    if type(v)~="table" then return false end
    for i=1,3 do if type(v[i])~="number" or v[i]~=v[i] or math.abs(v[i])>100000 then return false end end
    return true
end
local function copy(value)
    if type(value)~="table" then return value end
    local result={}
    for key,item in value do result[key]=copy(item) end
    return result
end
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function same_owner(a,b) return a.owner_episode~="0" and a.owner_episode==b.owner_episode end
local function riding(n) return n.state==100 or n.state==103 end
local function same_surface(origin,id)
    if id==nil or id=="0" then return false end
    for _,contact in origin.contacts do if contact.surface_revision==id then return true end end
    return false
end
function Takeoff.new() return setmetatable({phase="idle",transition_at=0},Takeoff) end
function Takeoff:reset()
    self.phase="idle";self.transition_at=0
    self.previous,self.origin,self.lip,self.takeoff=nil,nil,nil,nil
end
function Takeoff:cancel()
    self.phase="cancelled";self.transition_at=0;self.takeoff=nil
end
function Takeoff:same_flight(n)
    local start=self.takeoff and self.takeoff.native
    return start and n.valid and same_owner(n,start) and n.airborne
        and n.airborne_episode==start.airborne_episode and n.air_departure==start.air_departure or false
end
function Takeoff:eligible(n,now)
    return self.phase=="native_air" and self:same_flight(n) and now>=n.sampled_at
        and now-n.sampled_at<=150 and now>=self.takeoff.native.sampled_at
        and now-self.takeoff.native.sampled_at<=4000
end
function Takeoff:observe(value)
    local n=value and value.native
    if not value or not value.enabled or value.contested or not n or not n.valid or n.owner_episode=="0"
        or not finite(value.position) or not finite(value.velocity)
        or type(value.seconds)~="number" or value.seconds~=value.seconds
        or value.seconds<f(.001) or value.seconds>f(.1) then
        self:cancel();self.previous=nil;return self.phase
    end
    local prior=self.previous
    if prior and (not same_owner(n,prior.native) or n.sampled_at<prior.native.sampled_at
        or n.sampled_at-prior.native.sampled_at>150) then
        self:reset();prior=nil
    end
    if prior and not later(n.step,prior.native.step) then return self.phase end
    local ramp=value.native_ramp
    if not n.airborne then
        local before=prior and prior.native_ramp
        if ramp and value.supported and before and prior.supported and not prior.native.airborne
            and n.sampled_at>=prior.native.sampled_at and n.sampled_at-prior.native.sampled_at<=100
            and ramp.normal[2]<f(before.normal[2]-f(.005))
            and dot(sub(ramp.normal,before.normal),value.velocity)<f(-.05)
            and value.position[2]>f(prior.position[2]+f(.005))
            and length(sub(value.position,prior.position))<3 then self.transition_at=n.sampled_at end
        local curved=self.transition_at~=0 and n.sampled_at>=self.transition_at
            and n.sampled_at-self.transition_at<=500
        local steep=curved and ramp and value.supported and riding(n) and n.mode<=2
            and ramp.normal[2]>=f(-.01) and ramp.normal[2]<f(.55) and value.velocity[2]>2
            and dot(value.up,ramp.normal)>f(.7) and math.abs(dot(value.velocity,ramp.normal))<2
        if steep then
            self.origin=copy(ramp);self.lip=copy(value);self.phase="rising_support"
        else
            local lip,origin=self.lip,self.origin
            local retained=self.phase=="rising_support" and curved and value.supported and not ramp and lip
                and n.sampled_at>=lip.native.sampled_at and n.sampled_at-lip.native.sampled_at<=100
                and same_owner(n,lip.native) and riding(n) and n.mode<=2 and not n.rail_family
                and value.velocity[2]>2 and finite(value.contact_point) and finite(value.contact_normal)
                and math.abs(f(dot(value.contact_normal,value.contact_normal)-1))<f(.02)
                and dot(value.contact_normal,origin.normal)>f(.9) and dot(value.up,value.contact_normal)>f(.7)
                and math.abs(dot(value.velocity,value.contact_normal))<2
                and length(sub(value.position,value.contact_point))<f(1.2)
                and length(sub(value.position,lip.position))<2 and same_surface(origin,value.surface_revision)
            if retained then
                self.lip=copy(value);lip=self.lip
                origin.point=copy(value.contact_point);origin.normal=copy(value.contact_normal)
            end
            local departing=self.phase=="rising_support" and (not value.supported or not ramp) and lip
                and same_owner(n,lip.native) and n.sampled_at>=lip.native.sampled_at
                and n.sampled_at-lip.native.sampled_at<=100 and riding(n) and n.mode<=2 and not n.rail_family
                and value.velocity[2]>2 and dot(value.up,origin.normal)>f(.7)
                and length(sub(value.position,lip.position))<2
            self.phase=if departing then "rising_support" else "idle"
        end
    elseif not prior or not prior.native.airborne then
        local lip=self.lip
        if self.phase=="rising_support" and prior and n.airborne_started_known and lip
            and n.airborne_started_at>=lip.native.sampled_at and n.sampled_at>=lip.native.sampled_at
            and n.sampled_at-lip.native.sampled_at<=100 and n.airborne_started_at-lip.native.sampled_at<=100
            and value.velocity[2]>2 and not n.rail_family and n.mode<=2 then
            self.takeoff=copy(value);self.phase="native_air"
        else self:cancel() end
    elseif self.phase=="native_air" and not self:same_flight(n) then self:cancel() end
    self.previous=copy(value)
    return self.phase
end
return Takeoff
