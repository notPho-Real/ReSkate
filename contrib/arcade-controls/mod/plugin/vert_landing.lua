-- Landing recognition migrated from the accepted native policy. This module
-- observes original physics history; it never moves the board or consumes input.
-- A native execution lease and the shared trigger journal remain mandatory.
local Window={}
Window.__index=Window
local before_ms,after_ms=180,250
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function scale(v,k) return {f(v[1]*k),f(v[2]*k),f(v[3]*k)} end
local function length(v) return f(math.sqrt(dot(v,v))) end
local function finite(v)
    if type(v)~="table" then return false end
    for i=1,3 do if type(v[i])~="number" or v[i]~=v[i] or math.abs(v[i])>100000 then return false end end
    return true
end
local function unit(v)
    local n=length(v)
    if n~=n or n==math.huge or n<f(.00001) then return nil end
    return {f(v[1]/n),f(v[2]/n),f(v[3]/n)}
end
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function at_least(a,b) return a==b or later(a,b) end
local function next_id(value)
    if value=="18446744073709551615" then return nil end
    local prefix=value
    local zeros=""
    while string.sub(prefix,-1)=="9" do
        prefix=string.sub(prefix,1,-2);zeros..="0"
    end
    if prefix=="" then return "1"..zeros end
    return string.sub(prefix,1,-2)..tostring(tonumber(string.sub(prefix,-1))+1)..zeros
end
local function owner(a,b)
    return a and b and a.valid and b.valid and a.owner_episode~="0" and a.owner_episode==b.owner_episode
end
local function fresh(n,now)
    return n and n.valid and n.owner_episode~="0" and n.contact_revision~="0"
        and n.action_revision~="0" and n.step~="0" and now>=n.sampled_at and now-n.sampled_at<=150
end
local function riding(n)
    return (n.state==100 or n.state==103) and (n.contacts==0x4000 or n.contacts==0x8000 or n.contacts==0xc000)
end
local function copy(value)
    local result=table.clone(value);result.native=table.clone(value.native)
    for _,key in {"position","velocity","up","contact_normal"} do
        if value[key] then result[key]=table.clone(value[key]) end
    end
    return result
end
function Window.new() return setmetatable({},Window) end
function Window:reset()
    self.takeoff,self.last_air,self.approach_frame,self.contact=nil,nil,nil,nil
    self.support_contact,self.curved_publication,self.publication_at=nil,nil,nil
end
function Window:begin(value)
    self:reset();self.takeoff=copy(value);self.last_air=copy(value)
end
function Window:flight(n)
    local t=self.takeoff and self.takeoff.native
    return owner(n,t) and n.airborne and n.airborne_episode==t.airborne_episode and n.air_departure==t.air_departure or false
end
function Window:publication(air,now)
    if not self:flight(air) then return false end
    local previous=self.last_air.native
    if now<air.sampled_at or now<previous.sampled_at or now-previous.sampled_at>100
        or not at_least(air.step,previous.step)
        or air.sampled_at-self.takeoff.native.sampled_at<150 or self.last_air.velocity[2]>=f(-.1) then return false end
    if not self.publication_at then self.publication_at=now end
    return now>=self.publication_at and now-self.publication_at<=100
end
function Window:support_publication(value)
    local n,air=value.native,self.last_air and self.last_air.native
    if not self.publication_at or self.contact or not owner(n,air) or not value.enabled or value.contested
        or not value.supported or n.airborne or n.rail_family or n.airborne_episode~=air.airborne_episode
        or n.air_departure~=next_id(air.air_departure) or not riding(n) or n.mode~=1
        or n.sampled_at<self.publication_at or n.sampled_at-self.publication_at>100
        or not finite(value.position) or not finite(value.velocity) or not finite(value.up)
        or not value.ramp_valid or not value.has_shape then return false end
    local normal=unit(value.contact_normal)
    if not normal or normal[2]<f(-.01) or dot(value.up,normal)<.5
        or length(sub(value.velocity,scale(normal,dot(value.velocity,normal))))<1 then return false end
    if not self.support_contact then self.support_contact=table.clone(n) end
    if normal[2]>=f(.1) and not self.curved_publication then self.curved_publication=table.clone(n) end
    return true
end
function Window:support_publication_at()
    local witness=self.curved_publication or self.support_contact
    return if witness then witness.sampled_at else 0
end
function Window:contact_started_at()
    if self.publication_at then return self.publication_at end
    return if self.support_contact then self.support_contact.sampled_at else self.contact.sampled_at
end
function Window:observe(value)
    if not self.takeoff or not self.takeoff.native.valid then return end
    local n,previous=value.native,self.last_air.native
    if not value.enabled or value.contested or not owner(n,self.takeoff.native)
        or not finite(value.position) or not finite(value.velocity) or n.rail_family or n.mode>2
        or n.sampled_at<previous.sampled_at or n.sampled_at-self.takeoff.native.sampled_at>5000 then self:reset();return end
    if not later(n.step,previous.step) then return end
    if n.airborne then
        if self.contact or not self:flight(n) or n.sampled_at-previous.sampled_at>100 then self:reset()
        else self.last_air=copy(value) end
        return
    end
    if n.airborne_episode~=previous.airborne_episode or n.air_departure~=next_id(previous.air_departure)
        or (n.state~=100 and n.state~=103 and n.state~=101) then self:reset();return end
    if self.contact then
        if n.sampled_at-self:contact_started_at()>after_ms then self:reset() end
        return
    end
    local physical=self:support_publication_at()
    local witness=if physical~=0 then physical else self.publication_at or previous.sampled_at
    if n.sampled_at<witness or n.sampled_at-witness>100 or n.sampled_at-self.takeoff.native.sampled_at<150
        or self.last_air.velocity[2]>=f(-.1) then self:reset();return end
    if not value.supported then
        if not self.publication_at and not self.support_contact and riding(n) and n.mode<=1
            and n.flip_known and n.flip_id==-1 and n.selection_revision~="0"
            and n.selection_revision==previous.selection_revision and n.request_flags==previous.request_flags then
            self:publication(previous,n.sampled_at)
        end
        return
    end
    local normal=unit(value.contact_normal)
    if (n.state~=100 and n.state~=103) or not normal or normal[2]<f(-.01)
        or dot(value.up,normal)<.5 or length(sub(value.velocity,scale(normal,dot(value.velocity,normal))))<1
        or not value.has_shape then self:reset();return end
    if normal[2]<f(.1) then
        if not self.support_contact then self.support_contact=table.clone(n) end
        return
    end
    self.contact=table.clone(n)
end
function Window:approach(source,patch)
    if not self:flight(source) or source.step~=self.last_air.native.step or not patch.valid
        or self.last_air.velocity[2]>=f(-.1) or source.sampled_at-self.takeoff.native.sampled_at<150 then return false end
    local normal=patch.normal
    if not finite(normal) or normal[2]<f(.1) or math.abs(f(dot(normal,normal)-1))>f(.02) then return false end
    local distance=dot(sub(self.last_air.position,patch.point),normal)
    local closing=f(-dot(self.last_air.velocity,normal))
    if distance~=distance or math.abs(distance)==math.huge or distance<0 or distance>1.5 or closing<f(.2)
        or f(distance/closing)>f(f(before_ms)*f(.001)) then return false end
    self.approach_frame=table.clone(source);return true
end
function Window:available(current,now)
    if not owner(current,self.takeoff and self.takeoff.native) or now<current.sampled_at
        or now-current.sampled_at>100 or current.rail_family or current.mode>2 then return false end
    if self.contact then
        return not current.airborne and at_least(current.step,self.contact.step)
            and current.airborne_episode==self.contact.airborne_episode and current.air_departure==self.contact.air_departure
            and (current.state==100 or current.state==103 or current.state==101)
            and now>=self.contact.sampled_at and now-self:contact_started_at()<=after_ms
    end
    local approach=self.approach_frame
    return self:flight(current) and approach~=nil and now>=approach.sampled_at
        and now-approach.sampled_at<=100 and at_least(current.step,approach.step)
end
function Window:deadline(origin,edge,current,now)
    if not self:available(current,now) or not fresh(origin,edge)
        or origin.owner_episode~=self.takeoff.native.owner_episode or not at_least(origin.step,self.takeoff.native.step)
        or edge<self.takeoff.native.sampled_at or now<edge or now-edge>before_ms+after_ms
        or origin.rail_family or origin.airborne_episode~=self.takeoff.native.airborne_episode then return 0 end
    if origin.airborne then
        if origin.air_departure~=self.takeoff.native.air_departure then return 0 end
    elseif not self.contact or origin.air_departure~=self.contact.air_departure
        or (origin.state~=100 and origin.state~=103) then return 0 end
    if self.contact then
        local started=self:contact_started_at()
        if (edge<started and started-edge>before_ms) or (edge>=started and edge-started>after_ms) then return 0 end
        return math.min(edge+before_ms+after_ms,started+after_ms)
    end
    if not origin.airborne or math.abs(edge-self.approach_frame.sampled_at)>100 then return 0 end
    return edge+before_ms+after_ms
end
function Window:contact_publication_pending(current,now)
    if not self.last_air then return false end
    local air=self.last_air.native
    local witness=self.curved_publication or self.support_contact or air
    local pending
    if self.support_contact then
        pending=at_least(current.step,witness.step) and now>=witness.sampled_at and now-witness.sampled_at<=100
    elseif self.publication_at then pending=now>=self.publication_at and now-self.publication_at<=100
    else
        pending=(current.step==next_id(air.step) or current.step==next_id(next_id(air.step) or "18446744073709551615"))
            and current.sampled_at>=air.sampled_at and current.sampled_at-air.sampled_at<=100
    end
    return not self.contact and air.valid and pending and fresh(current,now) and not current.airborne and not current.rail_family
        and current.owner_episode==air.owner_episode and later(current.step,air.step)
        and current.airborne_episode==air.airborne_episode and current.air_departure==next_id(air.air_departure)
        and (current.state==100 or current.state==103) and current.mode<=2 and self.last_air.velocity[2]<f(-.1)
        and current.sampled_at-self.takeoff.native.sampled_at>=150 or false
end
function Window:ready(current,now)
    return self.contact~=nil and self:available(current,now) and current.contacts==0xc000 and current.state==100 and current.mode<=1
end
return Window
