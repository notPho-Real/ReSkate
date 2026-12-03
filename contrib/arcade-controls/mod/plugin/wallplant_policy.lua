-- Gameplay qualification and response selection from the retained wallplant
-- policy. The live adapter selects these bounds for native execution. Authenticated geometry facts
-- must come from the SDK; this module grants no body/animation/input ownership.
-- geometry_current means a fresh owner/episode-bound query scope; contact.current
-- means the existing collision-or-query, static surface, body and freshness checks
-- passed. Neither fact may be reconstructed from a point, normal or material name.
-- A proposed response must still pass the existing one-shot native transaction,
-- physical hold/rebound and cancellation checks before touching the board.
local Plant={}
Plant.__index=Plant
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function finite(x) return type(x)=="number" and x==x and math.abs(x)<math.huge end
local function vector(v,limit)
    if type(v)~="table" then return false end
    for i=1,3 do if not finite(v[i]) or math.abs(v[i])>=limit then return false end end
    return true
end
local function length2(x,z) return f(math.sqrt(x*x+z*z)) end
local function length3(v) return f(math.sqrt(v[1]*v[1]+v[2]*v[2]+v[3]*v[3])) end
local function fresh(n,now)
    return n and n.valid and n.owner_episode~="0" and n.contact_revision~="0"
        and n.action_revision~="0" and n.step~="0" and now>=n.sampled_at and now-n.sampled_at<=150
end
local function flight(a,b)
    return a.airborne and a.airborne_episode==b.airborne_episode and a.air_departure==b.air_departure
end
function Plant.new()
    local self=setmetatable({},Plant);self:reset();return self
end
function Plant:reset()
    self.seen="0";self.owner=nil;self.used=false;self.separated=false
    self.used_contact=nil;self.used_at=0;self.used_step="0"
end
-- Ordinary cancellation cannot replay an already observed physical edge.
function Plant:cancel() self.separated=false end
function Plant:step(frame,contact,press)
    local edge=press.fresh_a and press.sequence~="0" and later(press.sequence,self.seen)
    if later(press.sequence,self.seen) then self.seen=press.sequence end
    local n,now=frame.native,frame.now
    if not frame.enabled or not frame.focused or not frame.controller_owned or frame.competing_owner
        or not n.valid or n.owner_episode=="0" or n.step=="0" or not n.airborne or n.rail_family
        or n.airborne_episode=="0" or not n.airborne_started_known or not frame.takeoff_observed
        or not frame.clearance_known or now<n.sampled_at or now-n.sampled_at>150
        or not frame.geometry_current or not finite(frame.ground_clearance)
        or frame.ground_clearance<f(24*f(.0254)) or not vector(frame.velocity,1000) then
        self:cancel();return nil,"policy_frame"
    end
    if self.owner~=n.owner_episode then
        self.owner=n.owner_episode;self.used=false;self.separated=false
    end
    if self.used and frame.separated and later(n.step,self.used_step) then self.separated=true end
    local origin=press.native
    if not edge or not origin.required or not fresh(origin,now) or not origin.airborne or origin.rail_family
        or origin.owner_episode~=n.owner_episode or origin.contact_revision~=n.contact_revision
        or origin.action_revision~=n.action_revision or not flight(origin,n) or later(origin.step,n.step)
        or press.pressed_at>now or now-press.pressed_at>150 or press.pressed_at<n.airborne_started_at
        or not contact.current then return nil,"policy_press_contact" end
    if self.used and (not self.separated or contact.identity==self.used_contact or now<self.used_at
        or now-self.used_at<1000 or contact.sampled_at<=self.used_at) then return nil,"policy_repeat" end
    local normal=table.clone(contact.normal)
    local size=length3(normal)
    if not finite(size) or math.abs(f(size-1))>f(.01) then return nil,"policy_normal" end
    for i=1,3 do normal[i]=f(normal[i]/size) end
    if math.abs(normal[2])>f(.1) then return nil,"policy_wall_normal" end
    normal[2]=0
    local horizontal=length2(normal[1],normal[3])
    normal[1]=f(normal[1]/horizontal);normal[3]=f(normal[3]/horizontal)
    local function dot(v) return f(f(v[1]*normal[1])+f(v[3]*normal[3])) end
    local incoming=f(-dot(contact.approach_velocity))
    local approach=length2(contact.approach_velocity[1],contact.approach_velocity[3])
    local current=dot(frame.velocity)
    -- These are independently authenticated producer receipts, not inferred
    -- from outward velocity or a nearby ray. Native execution rechecks them.
    local response=contact.reconstructed or contact.collision_response
    local angle=f(f(f(20*f(math.pi))/180))
    if length3(contact.approach_velocity)<f(f(.01)*f(.0254)) or not (incoming>0) or not (approach>0)
        or f(incoming/approach)<f(math.sin(angle)) then return nil,"policy_approach" end
    if current>0 and not response then return nil,"policy_outward_unproven" end
    local reflected={f(contact.approach_velocity[1]+f(f(2*incoming)*normal[1])),0,
        f(contact.approach_velocity[3]+f(f(2*incoming)*normal[3]))}
    local speed=length2(reflected[1],reflected[3])
    local exit=math.max(f(200*f(.0254)),f(speed-f(225*f(.0254))))
    local direction
    if speed>f(f(.0001)*f(.0254)) then direction={f(reflected[1]/speed),0,f(reflected[3]/speed)}
    else direction={f(-contact.approach_velocity[1]/approach),0,f(-contact.approach_velocity[3]/approach)} end
    if current>0 and current>=f(exit*dot(direction)) then return nil,"policy_exit_already_reached" end
    local after={f(direction[1]*exit),f(500*f(.0254)),f(direction[3]*exit)}
    if not vector(after,1000) then return nil,"policy_result" end
    self.used=true;self.separated=false;self.used_contact=contact.identity
    self.used_at=now;self.used_step=n.step
    return {normal=normal,after=after,reflected=reflected,hold_forward=direction,
        before=table.clone(frame.velocity),contact=contact.identity,input_sequence=press.sequence,issued_at=now,hold_ms=160},
        "command_ready"
end
-- Gameplay coefficients travel with the original input request. Native code
-- performs the geometry and reflection at the authenticated AIR boundary using
-- measured velocity, never a Lua frame's extrapolated board position.
function Plant.parameters()
    local inches=f(.0254)
    local speed=f(f(450*inches)*f(1.77))
    local reach=math.min(f(19.25),f(f(f(speed*speed)/f(2*f(1350*inches)))+f(24*inches)))
    local floor={}
    for _,offset in {{0,0},{-.25,0},{.25,0},{0,-.25},{0,.25}} do
        table.insert(floor,{from={offset[1],.75,offset[2]},to={offset[1],-reach,offset[2]}})
    end
    return {hold_ms=160,minimum_clearance=f(24*inches),floor=floor,
        patch={half_width=f(24*inches),half_height=f(24*inches),maximum_normal_y=f(.1)},
        probe={origin_offset=f(f(8.1)*inches),extension=f(10*inches),minimum_up_y=f(.1)},
        anchor={distance=f(f(27.6)*inches),maximum_displacement=f(f(27.6)*inches),maximum_normal_y=f(.1)},
        response={minimum_incidence=f(math.sin(f(f(20*f(math.pi))/180))),
            speed_loss=f(225*inches),minimum_speed=f(200*inches),vertical_speed=f(500*inches),
            maximum_normal_y=f(.1),minimum_approach_speed=f(f(.01)*inches),
            zero_horizontal_speed=f(f(.0001)*inches)}}
end
return Plant
