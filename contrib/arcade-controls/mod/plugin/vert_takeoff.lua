-- Correlated original-physics portion of the retained vert departure policy.
-- This recognizes a flight; it grants no trigger claim or native motion lease.
-- Publication repair retains evidence only; execution needs native ownership.
local Landing=require("vert_landing")
local Takeoff={}
Takeoff.__index=Takeoff
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function length(v) return f(math.sqrt(dot(v,v))) end
local function horizontal(v)
    local result={v[1],0,v[3]}
    local size=length(result)
    if size~=size or size==math.huge or size<f(.00001) then return {0,0,0} end
    for i=1,3 do result[i]=f(result[i]/size) end
    return result
end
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
-- Exact bounded subtraction keeps generations beyond Lua's integer range.
local function distance(a,b)
    if a==b then return 0 end
    if not later(a,b) then return nil end
    local digits,borrow={},0
    for i=0,#a-1 do
        local x=tonumber(string.sub(a,#a-i,#a-i))-borrow
        local j=#b-i
        local y=if j>0 then tonumber(string.sub(b,j,j)) else 0
        borrow=if x<y then 1 else 0
        table.insert(digits,1,tostring(x-y+borrow*10))
    end
    local result=string.gsub(table.concat(digits),"^0+","")
    if #result>3 then return nil end
    local value=tonumber(result) or 0
    return if value<=100 then value else nil
end
local function supported(n)
    return riding(n) and (n.contacts==0x4000 or n.contacts==0x8000 or n.contacts==0xc000)
end
local function clear_publications(self)
    self.publication_frame,self.publication_live,self.takeoff_gap,self.takeoff_live=nil,nil,nil,nil
    self.takeoff_confirmation_step=nil
    self.push_gap_selection,self.push_gap_stance,self.mode_gap_selection=nil,nil,nil
end
local function cadence(a,b)
    return a==a and math.abs(a)<math.huge and math.abs(f(a-b))<f(.00001)
end
local function same_sample(n,live)
    return n.state==live.state and n.mode==live.mode and n.contacts==live.contacts
        and n.request_flags==live.request_flags
end
local function idle_actor(n,prior)
    return n.flip_known and n.flip_id==-1 and n.selection_revision~="0"
        and prior.flip_known and prior.flip_id==-1 and n.selection_revision==prior.selection_revision
end

local function flight_phase(self)
    return self.phase=="native_air" or self.phase=="requested"
        or self.phase=="released" or self.phase=="native_owned"
end
local function clear_request(self)
    self.request_sequence=nil;self.plan=nil;self.released_plan=nil;self.native_submission=nil;self.suspended=false
end
local function position(p,v,gravity,seconds)
    local result={}
    for i=1,3 do result[i]=f(p[i]+f(v[i]*seconds)) end
    result[2]=f(result[2]-f(f(f(f(.5)*gravity)*seconds)*seconds))
    return result
end
local function equal_vector(a,b)
    return a and b and a[1]==b[1] and a[2]==b[2] and a[3]==b[3]
end
function Takeoff.new() return setmetatable({phase="idle",transition_at=0,unavailable_at=0,landing=Landing.new(),
    travel_direction={0,0,0},measured_gravity=0,gravity_samples=0},Takeoff) end
function Takeoff:reset()
    clear_publications(self)
    clear_request(self)
    self.phase="idle";self.transition_at=0;self.unavailable_at=0;self.landing_gap=nil;self.landing:reset()
    self.previous,self.origin,self.lip,self.takeoff=nil,nil,nil,nil
    self.travel_direction={0,0,0};self.measured_gravity=0;self.gravity_samples=0
end
function Takeoff:cancel()
    clear_publications(self)
    clear_request(self)
    self.phase="cancelled";self.transition_at=0;self.takeoff=nil;self.landing_gap=nil;self.landing:reset()
end
function Takeoff:same_flight(n)
    local start=self.takeoff and self.takeoff.native
    return start and n.valid and same_owner(n,start) and n.airborne
        and n.airborne_episode==start.airborne_episode and n.air_departure==start.air_departure or false
end
function Takeoff:direction() return copy(self.travel_direction) end
function Takeoff:gravity() return if self.gravity_samples>=2 then self.measured_gravity else 0 end

function Takeoff:matches(n,now)
    return self:same_flight(n) and n.sampled_at>self.unavailable_at
        and now>=n.sampled_at and now-n.sampled_at<=150
end
-- Original press identity and its deadline never move with a query retry.
-- This is plugin policy; it cannot consume the SDK journal or write motion.
function Takeoff:request(n,now,edge,sequence,intent)
    if type(sequence)~="string" or sequence=="0" or not self:eligible(n,now)
        or edge<self.takeoff.native.sampled_at or now<edge or now-edge>150 then return false end
    self.request_sequence=sequence;self.request_at=edge;self.phase="requested"
    local selected=horizontal(intent or {0,0,0})
    if length(selected)>f(.9) and dot(selected,self.travel_direction)>0 then self.travel_direction=selected end
    return true
end
function Takeoff:pending(n,now)
    return self.phase=="requested" and self.request_sequence~=nil and now>=self.request_at
        and now-self.request_at<=150 and self:matches(n,now)
end
-- Clearance must come from the native query connection. Copying a plan here
-- neither authenticates that query nor grants the native writer permission.
function Takeoff:stage(plan,source,now,query_gravity)
    query_gravity=f(if query_gravity==nil then self:gravity() else query_gravity)
    local transfer=plan and (plan.action=="spine" or plan.action=="hip" or plan.action=="acid_drop")
        and plan.destination and plan.destination.valid and #plan.destination.samples==9
        and finite(plan.landing) and finite(plan.normal)
        and (plan.action=="acid_drop" or (plan.crest and #plan.crest==3))
    if not self:pending(source.native,now) or not plan or (plan.action~="level_out" and not transfer) or not plan.clear
        or not finite(source.position) or not finite(source.velocity)
        or not source.native.flip_known or source.native.flip_id~=-1
        or query_gravity~=query_gravity or query_gravity<0 or query_gravity>60 then return false end
    self.plan=copy(plan);self.planned=copy(source);self.planned_gravity=query_gravity
    return true
end
function Takeoff:consume(n,seconds,now,velocity)
    local planned=self.planned
    if not self:pending(n,now) or not self.plan or not same_owner(planned.native,n)
        or later(planned.native.step,n.step) or now<planned.native.sampled_at
        or now-planned.native.sampled_at>50 then
        if self.request_sequence and now>=self.request_at and now-self.request_at>150 then
            self.request_sequence=nil;self.plan=nil
            if self.phase=="requested" and self:matches(n,now) then self.phase="native_air"
            else self:cancel();return nil,"expired_flight" end
        end
        return nil,"none"
    end
    if not n.flip_known or n.flip_id~=-1 then self.plan=nil;return nil,"none" end
    local steps=distance(n.step,planned.native.step)
    local elapsed=if steps then f(steps*planned.seconds) else math.huge
    local expected=copy(planned.velocity);expected[2]=f(expected[2]-f(self.planned_gravity*elapsed))
    local reason=if elapsed>f(.05) then "plan_age"
        elseif math.abs(f(seconds-planned.seconds))>f(.00001) then "plan_cadence"
        elseif length(sub(velocity,expected))>f(.3) then "plan_velocity"
        elseif length(sub(self.previous.position,position(planned.position,planned.velocity,self.planned_gravity,elapsed)))>f(.25)
            then "plan_position" else nil
    if reason then self.plan=nil;return nil,reason end
    local result=copy(self.plan)
    for i=1,3 do result.velocity[i]=f(velocity[i]+f(result.velocity[i]-planned.velocity[i])) end
    self.released_plan=copy(result);self.released_at=now
    self.plan=nil;self.request_sequence=nil;self.phase="released";self.previous.velocity=copy(result.velocity)
    return result,"none"
end
-- Called only with a successful native AIR/body transaction receipt. The live
-- adapter must not call this on input delivery or a Lua proposal alone.
function Takeoff:submitted_native_level_out(n,now,plan)
    local prior=self.previous and self.previous.native
    local released=self.released_plan
    if self.phase~="released" or self.suspended or not self:matches(n,now) or not prior
        or n.step~=prior.step or n.sampled_at~=prior.sampled_at
        or n.action_revision~=prior.action_revision or n.contact_revision~=prior.contact_revision
        or n.mode_revision~=prior.mode_revision or n.selection_revision~=prior.selection_revision
        or n.request_flags~=prior.request_flags or n.state~=201 or n.contacts~=0 or n.mode>2
        or n.rail_family or not n.flip_known or n.flip_id~=-1 or now<self.released_at or now-self.released_at>50
        or not plan or plan.action~="level_out" or not plan.clear or plan.destination
        or not released or released.action~="level_out"
        or not equal_vector(plan.velocity,released.velocity) or not equal_vector(plan.normal,released.normal) then return false end
    self.phase="native_owned";return true
end
-- The SDK already performed the bounded source-motion rebase at the native
-- callback. Reconcile its immutable receipt without replaying consume() against
-- a later client sample or replacing an observation with requested velocity.
function Takeoff:submitted_owned_level_out(receipt,held)
    if not held or not held.plan or held.plan.action~="level_out" or held.plan.destination then return false end
    return self:submitted_owned_flight(receipt,held)
end
function Takeoff:submitted_owned_flight(receipt,held)
    local n=receipt and receipt.frame
    local source=held and held.source and held.source.native
    local plan=held and held.plan
    if not receipt or receipt.status~="submitted" or not n or not source or not plan
        or receipt.ticket~=held.ticket or receipt.sequence~=held.sequence
        or not finite(receipt.velocity) or not self:same_flight(n) or self.phase=="cancelled"
        or not same_owner(n,source) or later(source.step,n.step)
        or n.sampled_at<source.sampled_at or receipt.at<n.sampled_at
        or receipt.at>=held.deadline or receipt.at-source.sampled_at>50
        or n.action_revision~=source.action_revision or n.contact_revision~=source.contact_revision
        or n.mode_revision~=source.mode_revision or n.selection_revision~=source.selection_revision
        or n.request_flags~=source.request_flags or n.state~=201 or n.contacts~=0 or n.mode>2
        or n.rail_family or not n.flip_known or n.flip_id~=-1
        or not plan.clear then return false end
    if plan.action~="level_out" then
        if (plan.action~="spine" and plan.action~="hip" and plan.action~="acid_drop")
            or not plan.destination or not plan.destination.valid or #plan.destination.samples~=9
            or not finite(plan.landing) or not finite(plan.normal)
            or (plan.action~="acid_drop" and (not plan.crest or #plan.crest~=3)) then return false end
    elseif plan.destination then return false end
    self.request_sequence=nil;self.plan=nil
    self.released_plan=copy(plan);self.released_plan.velocity=copy(receipt.velocity)
    self.released_at=receipt.at;self.native_submission=copy(receipt)
    -- A receipt may arrive after later original physics rows, including landing.
    -- Preserve those rows and their landing support/ownership unconditionally.
    local prior=self.previous and self.previous.native
    if prior and self:same_flight(prior) and not self.suspended then self.phase="native_owned" end
    return true
end
function Takeoff:retire_owned_motion()
    self.request_sequence=nil;self.plan=nil
    if self.phase=="requested" then self.phase="native_air" end
end
function Takeoff:eligible(n,now)
    return self.phase=="native_air" and self:same_flight(n) and n.sampled_at>self.unavailable_at and now>=n.sampled_at
        and now-n.sampled_at<=150 and now>=self.takeoff.native.sampled_at
        and now-self.takeoff.native.sampled_at<=4000
end
-- The caller supplies the SDK's separate publication observation. It never
-- changes the original frame or grants trigger/motion authority.
function Takeoff:observe_ramp_publication(publication)
    local value=publication and publication.observation
    local n=value and value.native
    local prior=self.previous and self.previous.native
    local live=publication and publication.live
    local now=publication and publication.at
    local ramp=value and value.native_ramp
    if self.phase~="rising_support" or not prior or not self.lip or not self.origin
        or self.takeoff_gap or self.landing_gap or not n or not n.valid or not live or publication.mismatches~=128
        or not value.enabled or value.contested or not value.supported or not ramp
        or not same_owner(n,prior) or n.airborne or prior.airborne or n.rail_family
        or n.state~=prior.state or live.state~=n.state or not supported(n) or not supported(live)
        or live.contacts==n.contacts or n.mode~=1 or prior.mode~=1 or live.mode~=1
        or n.request_flags~=prior.request_flags or live.request_flags~=n.request_flags
        or not n.flip_known or n.flip_id~=-1 or not prior.flip_known or prior.flip_id~=-1
        or not n.selection_revision or n.selection_revision=="0" or n.selection_revision~=prior.selection_revision
        or n.action_revision~=prior.action_revision or n.mode_revision~=prior.mode_revision
        or n.flip_wait_revision~=prior.flip_wait_revision or n.airborne_episode~=prior.airborne_episode
        or n.air_departure~=prior.air_departure then return false end
    local steps=distance(n.step,prior.step)
    local contacts=distance(n.contact_revision,prior.contact_revision)
    if not steps or steps==0 or not contacts or contacts>steps
        or steps*value.seconds>.100001 or (n.contacts~=prior.contacts and contacts==0)
        or n.sampled_at<=prior.sampled_at or n.sampled_at-prior.sampled_at>100
        or now<prior.sampled_at or now-prior.sampled_at>100 or now<n.sampled_at or now-n.sampled_at>100
        or n.sampled_at<=(self.unavailable_at or 0)
        or value.seconds~=value.seconds or math.abs(f(value.seconds-self.previous.seconds))>=f(.00001)
        or self.transition_at==0 or n.sampled_at<self.transition_at or n.sampled_at-self.transition_at>500
        or not finite(value.position) or not finite(value.velocity) or not finite(value.up)
        or not finite(ramp.normal) or math.abs(f(dot(ramp.normal,ramp.normal)-1))>f(.02)
        or ramp.normal[2]<f(-.01) or ramp.normal[2]>=f(.55) or value.velocity[2]<=2
        or dot(value.up,ramp.normal)<=f(.7) or math.abs(dot(value.velocity,ramp.normal))>=2
        or length(sub(value.position,self.previous.position))>=3 or dot(ramp.normal,self.origin.normal)<=f(.9)
        then return false end
    for _,contact in ramp.contacts do
        if not same_surface(self.origin,contact.surface_revision) then return false end
    end
    self.previous=copy(value);self.lip=copy(value);self.origin=copy(ramp);self.publication_frame=nil
    return true
end
function Takeoff:landing_witness()
    local support=self.landing:support_publication_at()
    return if support~=0 then support else self.landing_gap_at or 0
end
function Takeoff:unavailable(now,owner,enabled,contested)
    self.plan=nil
    self.unavailable_at=math.max(self.unavailable_at,now)
    local prior=self.previous and self.previous.native
    local witness=if self.landing_gap then self:landing_witness()
        elseif self.takeoff_gap then self.takeoff_gap.airborne_started_at else prior and prior.sampled_at or 0
    if not enabled or contested or owner=="0" or not prior or owner~=prior.owner_episode
        or now<witness or now-witness>100 then self:cancel();self.previous=nil
    elseif self.phase=="released" then self.suspended=true end
end
-- Landing publication withdraws flight immediately. It retains only the last
-- genuine AIR lineage until a subsequent original supported frame confirms it.
function Takeoff:landing_publication_gap(publication)
    local value=publication and publication.observation
    local n=value and value.native
    local live=publication and publication.live
    local prior=self.previous and self.previous.native
    local now=publication and publication.at
    if not n or not n.valid or not live or not prior or not same_owner(n,prior)
        or not later(n.step,prior.step) and n.step~=prior.step then return false end
    local gap=self.landing_gap
    if gap then
        local steps=distance(n.step,gap.step)
        return publication.mismatches==128 and now>=self:landing_witness()
            and now-self:landing_witness()<=100 and now>=n.sampled_at and now-n.sampled_at<=100
            and steps~=nil and steps>0 and value.seconds==value.seconds
            and math.abs(f(value.seconds-self.landing_gap_seconds))<f(.00001)
            and steps*value.seconds<=.100001 and n.sampled_at>gap.sampled_at
            and not n.airborne and not n.rail_family and n.airborne_episode==gap.airborne_episode
            and distance(n.air_departure,gap.air_departure)==1 and supported(n) and supported(live)
            and live.state==n.state and n.mode==1 and live.mode==1
            and n.request_flags==gap.request_flags and live.request_flags==n.request_flags
            and n.flip_known and n.flip_id==-1 and n.selection_revision==gap.selection_revision
    end
    local riding_live=riding(live)
    local mismatch=64+128+(if riding_live then 32 else 0)
    if publication.mismatches~=mismatch or not flight_phase(self) or not self:same_flight(n)
        or not self.landing:flight(n) or n.state~=201 or (live.state~=201 and not riding_live)
        or n.mode~=2 or live.mode~=1 or n.contacts~=0
        or (live.contacts~=0x4000 and live.contacts~=0x8000 and live.contacts~=0xc000)
        or now<n.sampled_at or now-n.sampled_at>100
        or n.sampled_at<self.takeoff.native.sampled_at or n.sampled_at-self.takeoff.native.sampled_at<150
        or self.previous.velocity[2]>=f(-.1) or n.request_flags~=prior.request_flags
        or live.request_flags~=n.request_flags or not n.flip_known or n.flip_id~=-1
        or not n.selection_revision or n.selection_revision=="0" or not prior.flip_known or prior.flip_id~=-1
        or n.selection_revision~=prior.selection_revision then return false end
    local steps=distance(n.step,prior.step)
    if not steps or steps>2 then return false end
    if not self.landing:publication(n,now) then return false end
    self.landing_gap=copy(n);self.landing_gap_at=now;self.landing_gap_seconds=value.seconds
    self.phase="cancelled";clear_request(self)
    return true
end
-- Preserve the original/live publisher contract through takeoff and idle
-- AIR. A live label never admits flight; a later original must confirm it.
function Takeoff:publication_gap(publication)
    local value=publication and publication.observation
    local n=value and value.native
    local live=publication and publication.live
    local prior=self.previous and self.previous.native
    local now=publication and publication.at
    local mismatch=publication and publication.mismatches or 0
    if mismatch==0 or bit32.band(mismatch,bit32.bnot(32+64+128+256))~=0
        or not n or not n.valid or not live or not prior or not same_owner(n,prior) then return false end
    local elapsed=distance(n.step,prior.step)
    if not elapsed then return false end
    local pending=self.takeoff_gap
    if pending then
        local expected=self.takeoff_live
        local steps=distance(n.step,pending.step)
        local confirmed_steps=distance(n.step,self.takeoff_confirmation_step)
        if self.phase~="rising_support" or not same_owner(n,pending) or now<n.sampled_at
            or now<pending.airborne_started_at or now-pending.airborne_started_at>100
            or n.sampled_at<pending.sampled_at or not steps or steps>2
            or not confirmed_steps or confirmed_steps*value.seconds>.100001
            or not cadence(value.seconds,self.takeoff_gap_seconds) or not n.airborne or n.rail_family
            or n.contacts~=0 or not n.flip_known or n.flip_id~=-1
            or n.selection_revision~=pending.selection_revision or n.airborne_episode~=pending.airborne_episode
            or n.air_departure~=pending.air_departure or not n.airborne_started_known
            or n.airborne_started_at~=pending.airborne_started_at then return false end
        if steps==0 then
            local changes=(if live.state~=n.state then 32 else 0)+(if live.mode~=n.mode then 64 else 0)
                +(if live.contacts~=n.contacts then 128 else 0)+(if live.request_flags~=n.request_flags then 256 else 0)
            return live.state==expected.state and live.mode==expected.mode and live.contacts==expected.contacts
                and live.request_flags==expected.request_flags and changes==mismatch
                and n.sampled_at==pending.sampled_at and n.state==pending.state and n.mode==pending.mode
                and n.request_flags==pending.request_flags and n.contact_revision==pending.contact_revision
                and n.action_revision==pending.action_revision and n.mode_revision==pending.mode_revision
                and n.flip_wait_revision==pending.flip_wait_revision
        end
        local advanced=pending.state==200 and expected.state==200 and n.state==201
        if n.sampled_at<=pending.sampled_at or (n.state~=expected.state and not advanced)
            or n.mode~=expected.mode or n.contacts~=expected.contacts or n.request_flags~=expected.request_flags then return false end
        local push_changed=live.request_flags~=n.request_flags
        local forward=mismatch==32 and n.state==200 and live.state==201 and n.mode==1 and live.mode==1 and not push_changed
        local idle=mismatch==64+(if push_changed then 256 else 0) and n.state==201 and live.state==201
            and n.mode==1 and live.mode==2 and (not push_changed or
                (bit32.bxor(n.request_flags,live.request_flags)==0x40 and bit32.band(live.request_flags,0x40)==0))
        if (not forward and not idle) or live.contacts~=0 then return false end
        self.takeoff_gap=copy(n);self.takeoff_live=copy(live);self.takeoff_gap_seconds=value.seconds
        return true
    end
    if self.landing_gap then return self:landing_publication_gap(publication) end
    local confirmed_takeoff=false
    if elapsed>2 or (n.airborne and n.state==200 and self.publication_frame) then
        local previous=self.publication_frame
        if self.phase~="rising_support" or not previous or not same_owner(n,previous) then return false end
        local steps=distance(n.step,previous.step)
        if not steps or steps==0 or steps>2 or n.sampled_at<=previous.sampled_at
            or n.sampled_at<prior.sampled_at or n.sampled_at-prior.sampled_at>100
            or elapsed*value.seconds>.100001 or not cadence(value.seconds,self.previous.seconds) then return false end
        local grounded=not n.airborne and riding(n) and n.airborne_episode==prior.airborne_episode
            and n.airborne_episode==previous.airborne_episode
        confirmed_takeoff=n.airborne and n.state==200 and n.contacts==0 and n.mode==1
            and not previous.airborne and riding(previous) and not prior.airborne
            and distance(n.airborne_episode,previous.airborne_episode)==1
            and previous.airborne_episode==prior.airborne_episode and n.airborne_started_known
            and n.airborne_started_at>previous.sampled_at and n.airborne_started_at<=n.sampled_at
        if (not grounded and not confirmed_takeoff) or n.rail_family or n.air_departure~=prior.air_departure
            or n.air_departure~=previous.air_departure or not same_sample(n,self.publication_live)
            or not n.flip_known or n.flip_id~=-1 or n.selection_revision~=previous.selection_revision
            or n.selection_revision~=prior.selection_revision then return false end
    end
    if now<n.sampled_at or now-n.sampled_at>100 or n.mode>2 then return false end
    local push_changed=live.request_flags~=n.request_flags
    local idle=mismatch==64+(if push_changed then 256 else 0) and self.phase=="native_air" and self:same_flight(n)
        and n.state==201 and live.state==201 and n.mode==1 and live.mode==2 and n.contacts==0 and live.contacts==0
        and not n.rail_family and (not push_changed or
            (bit32.bxor(n.request_flags,live.request_flags)==0x40 and bit32.band(live.request_flags,0x40)==0))
        and idle_actor(n,prior)
    if idle then
        self.mode_gap_selection=n.selection_revision
        if push_changed then self.push_gap_selection=n.selection_revision;self.push_gap_stance=live.request_flags end
        return true
    end
    if push_changed then
        if bit32.band(mismatch,256)==0 or bit32.band(mismatch,64)~=0 or self.phase~="rising_support"
            or (not riding(n) and not (confirmed_takeoff and (live.state==200 or live.state==201)
                and live.contacts==0 and bit32.band(live.request_flags,0x40)==0))
            or n.rail_family or bit32.bxor(n.request_flags,live.request_flags)~=0x40
            or not idle_actor(n,prior) then return false end
    elseif bit32.band(mismatch,256)~=0 then return false end
    if bit32.band(mismatch,64)~=0 then return self:landing_publication_gap(publication) end
    if live.mode~=n.mode then return false end
    local changed=(if live.state~=n.state then 32 else 0)+(if live.contacts~=n.contacts then 128 else 0)
    if changed+(if push_changed then 256 else 0)~=mismatch then return false end
    if riding(n) then
        local legal=live.state==n.state or (live.state==200 and live.contacts==0)
        if legal and push_changed then self.push_gap_selection=n.selection_revision;self.push_gap_stance=live.request_flags end
        if legal and self.phase=="rising_support" and not n.rail_family and not n.airborne and idle_actor(n,prior) then
            self.publication_frame=copy(n);self.publication_live=copy(live)
        else self.publication_frame=nil end
        return legal
    end
    local legal=(n.state==200 or n.state==201) and ((live.state==n.state and live.contacts==0)
        or (n.state==200 and live.state==201 and live.contacts==0) or supported(live))
    if legal and confirmed_takeoff then
        self.takeoff_gap=copy(n);self.takeoff_live=copy(live);self.takeoff_confirmation_step=n.step
        self.takeoff_gap_seconds=value.seconds
        if push_changed then self.push_gap_selection=n.selection_revision;self.push_gap_stance=live.request_flags end
    end
    return legal
end
local function landing_generations(n,air,seconds,previous_seconds)
    local steps=distance(n.step,air.step)
    local contacts=distance(n.contact_revision,air.contact_revision)
    return steps~=nil and steps>0 and contacts~=nil and contacts>0 and contacts<=steps
        and seconds==seconds and math.abs(f(seconds-previous_seconds))<f(.00001)
        and steps*seconds<=.100001 and distance(n.action_revision,air.action_revision)==1
        and distance(n.mode_revision,air.mode_revision)==1 and distance(n.flip_wait_revision,air.flip_wait_revision)==1
end
function Takeoff:observe_landing_publication(publication)
    local value=publication and publication.observation
    local n=value and value.native
    local live=publication and publication.live
    local prior=self.previous and self.previous.native
    local now=publication and publication.at
    if not n or not n.valid or not live or not prior or not value.native_ramp then return false end
    local gap=self.landing_gap
    if not gap then
        -- P43's missed AIR/live-ground callback: the first original ground and
        -- independently authenticated wheel geometry retain the same landing.
        if not flight_phase(self) or not self:same_flight(prior) or not self.landing:flight(prior)
            or not same_owner(n,prior) or publication.mismatches~=128 or n.airborne or n.rail_family
            or prior.state~=201 or prior.mode~=2 or prior.contacts~=0
            or n.airborne_episode~=prior.airborne_episode or distance(n.air_departure,prior.air_departure)~=1
            or not supported(n) or live.state~=n.state or n.mode~=1 or live.mode~=1 or not supported(live)
            or n.contacts==live.contacts or n.request_flags~=prior.request_flags or live.request_flags~=n.request_flags
            or not n.flip_known or n.flip_id~=-1 or not prior.flip_known or prior.flip_id~=-1
            or not n.selection_revision or n.selection_revision=="0" or n.selection_revision~=prior.selection_revision
            or not landing_generations(n,prior,value.seconds,self.previous.seconds)
            or n.sampled_at<=prior.sampled_at or n.sampled_at-prior.sampled_at>100
            or n.sampled_at<=self.unavailable_at or now<n.sampled_at or now-n.sampled_at>100 then return false end
        -- Match the native transaction's copy-then-commit: failed support must
        -- not publish a partial landing clock.
        local staged=setmetatable(copy(self.landing),getmetatable(self.landing))
        if not staged:publication(prior,n.sampled_at) or not staged:support_publication(value) then return false end
        self.landing=staged;self.landing_gap=copy(prior);self.landing_gap_at=n.sampled_at
        self.landing_gap_seconds=self.previous.seconds;self.phase="cancelled";clear_request(self)
        return true
    end
    if not self:landing_publication_gap(publication)
        or not landing_generations(n,gap,value.seconds,self.landing_gap_seconds) then return false end
    return self.landing:support_publication(value)
end
function Takeoff:observe(value)
    local n=value and value.native
    if not value or not value.enabled or value.contested or not n or not n.valid or n.owner_episode=="0"
        or not finite(value.position) or not finite(value.velocity)
        or type(value.seconds)~="number" or value.seconds~=value.seconds
        or value.seconds<f(.001) or value.seconds>f(.1) then
        self:cancel();self.previous=nil;return self.phase
    end
    if n.sampled_at<=self.unavailable_at then
        local gap=self.landing_gap
        local prior=self.previous and self.previous.native
        if gap and prior and same_owner(n,gap) and n.sampled_at>gap.sampled_at and n.sampled_at>prior.sampled_at
            and self.unavailable_at>=self:landing_witness() and self.unavailable_at-self:landing_witness()<=100
            and landing_generations(n,gap,value.seconds,self.landing_gap_seconds)
            and not n.airborne and not n.rail_family and n.airborne_episode==gap.airborne_episode
            and distance(n.air_departure,gap.air_departure)==1 and supported(n) and n.mode==1
            and n.request_flags==gap.request_flags and n.flip_known and n.flip_id==-1
            and n.selection_revision~="0" and n.selection_revision==gap.selection_revision and value.native_ramp then
            self.landing:support_publication(value)
        end
        return self.phase
    end
    local prior=self.previous
    if prior and (not same_owner(n,prior.native) or n.sampled_at<prior.native.sampled_at
        or (not self.landing_gap and not self.takeoff_gap and n.sampled_at-prior.native.sampled_at>150)) then
        self:reset();prior=nil
    end
    if prior and not later(n.step,prior.native.step) then return self.phase end
    self.publication_frame=nil
    local witness=if self.landing_gap then self:landing_witness()
        elseif self.takeoff_gap then self.takeoff_gap.airborne_started_at else prior and prior.native.sampled_at or 0
    if prior and self.unavailable_at>prior.native.sampled_at and (n.sampled_at<witness or n.sampled_at-witness>100) then
        self:cancel();self.previous=nil;prior=nil
    end
    local confirmed_takeoff=false
    if self.takeoff_gap then
        local pending,expected=self.takeoff_gap,self.takeoff_live
        self.takeoff_gap=nil
        local steps=distance(n.step,pending.step)
        local confirmed_steps=distance(n.step,self.takeoff_confirmation_step)
        local entered_idle=pending.state==200 and expected.state==201 and expected.mode==1 and n.state==201 and n.mode==2
            and steps==2 and distance(n.action_revision,pending.action_revision)==1
            and distance(n.mode_revision,pending.mode_revision)==1 and distance(n.contact_revision,pending.contact_revision)==2
            and n.flip_wait_revision==pending.flip_wait_revision
        if not same_owner(n,pending) or n.sampled_at<pending.airborne_started_at
            or n.sampled_at-pending.airborne_started_at>100 or not confirmed_steps or confirmed_steps*value.seconds>.100001
            or not steps or steps==0 or steps>2 or not n.airborne or (n.state~=200 and n.state~=201)
            or n.contacts~=0 or n.rail_family or n.airborne_episode~=pending.airborne_episode
            or n.air_departure~=pending.air_departure or not n.airborne_started_known
            or n.airborne_started_at~=pending.airborne_started_at or not n.flip_known or n.flip_id~=-1
            or n.selection_revision~=pending.selection_revision or n.state~=expected.state
            or (n.mode~=expected.mode and not entered_idle) or n.request_flags~=expected.request_flags
            or not cadence(value.seconds,self.takeoff_gap_seconds) then
            self:cancel();self.previous=nil;return self.phase
        end
        confirmed_takeoff=true
    end
    local gap=self.landing_gap
    if gap then
        local steps=distance(n.step,gap.step)
        local resumed=same_owner(n,gap) and n.sampled_at>=self:landing_witness()
            and n.sampled_at-self:landing_witness()<=100 and steps~=nil and steps>0
            and math.abs(f(value.seconds-self.landing_gap_seconds))<f(.00001) and steps*value.seconds<=.100001
            and n.airborne_episode==gap.airborne_episode and not n.rail_family and n.mode==1
            and n.request_flags==gap.request_flags and n.flip_known and n.flip_id==-1
            and n.selection_revision==gap.selection_revision
            and (n.contacts==0x4000 or n.contacts==0x8000 or n.contacts==0xc000)
            and (if n.airborne then n.state==201 and n.air_departure==gap.air_departure
                else riding(n) and distance(n.air_departure,gap.air_departure)==1)
        if not resumed then self:cancel();self.previous=nil;return self.phase end
        if n.airborne then self.previous=copy(value);return self.phase end
    end
    if self.push_gap_selection then
        local resumed=n.flip_known and n.flip_id==-1 and n.selection_revision==self.push_gap_selection
            and n.request_flags==self.push_gap_stance and not n.rail_family and n.mode<=2
            and (riding(n) or n.state==200 or n.state==201)
        self.push_gap_selection=nil
        if not resumed then self:cancel();self.previous=nil;return self.phase end
    end
    if self.mode_gap_selection then
        local resumed=self:same_flight(n) and n.state==201 and n.mode==2 and n.contacts==0
            and n.flip_known and n.flip_id==-1 and n.selection_revision==self.mode_gap_selection
        self.mode_gap_selection=nil
        if not resumed then self:cancel();self.previous=nil;return self.phase end
    end
    if self.phase=="released" and self.suspended then
        local steps=distance(n.step,prior.native.step)
        local elapsed=if steps then f(steps*prior.seconds) else math.huge
        local expected=copy(prior.velocity);expected[2]=f(expected[2]-f(self.measured_gravity*elapsed))
        local delta=sub(value.velocity,expected)
        if not self:same_flight(prior.native) or n.sampled_at-prior.native.sampled_at>100 or elapsed>f(.1)
            or math.abs(f(value.seconds-prior.seconds))>f(.00001)
            or (n.airborne and (not self:same_flight(n) or f(math.sqrt(delta[1]^2+delta[3]^2))>f(.3)
                or math.abs(delta[2])>.5
                or length(sub(value.position,position(prior.position,prior.velocity,self.measured_gravity,elapsed)))>f(.25))) then self:cancel() end
        self.suspended=false
    end
    self.landing:observe(value)
    if self.landing.contact or not self.landing.takeoff then self.landing_gap=nil end
    local ramp=value.native_ramp
    if not n.airborne then
        local landed=prior and self:same_flight(prior.native) and value.supported and riding(n)
            and (self.phase=="released" or self.phase=="native_owned")
            and self.released_plan and self.released_plan.action=="level_out"
        self.request_sequence=nil;self.plan=nil
        self.measured_gravity=0;self.gravity_samples=0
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
            self.phase=if departing then "rising_support" elseif landed then "landed" else "idle"
        end
    elseif not prior or not prior.native.airborne then
        local lip=self.lip
        if self.phase=="rising_support" and prior and n.airborne_started_known and lip
            and n.airborne_started_at>=lip.native.sampled_at and n.sampled_at>=lip.native.sampled_at
            and (confirmed_takeoff or n.sampled_at-lip.native.sampled_at<=100) and n.airborne_started_at-lip.native.sampled_at<=100
            and value.velocity[2]>2 and not n.rail_family and n.mode<=2 then
            self.takeoff=copy(value);self.phase="native_air";self.landing:begin(value)
            self.travel_direction=horizontal(self.origin.normal)
            for i=1,3 do self.travel_direction[i]=-self.travel_direction[i] end
        else self:cancel() end
    elseif flight_phase(self) and not self:matches(n,n.sampled_at) then self:cancel() end
    if self.phase=="released" and prior and prior.native.airborne and distance(n.step,prior.native.step)==1 then
        local delta=sub(value.velocity,prior.velocity)
        if f(math.sqrt(delta[1]^2+delta[3]^2))>f(.3) or math.abs(f(delta[2]+f(self.measured_gravity*value.seconds)))>.5 then self:cancel() end
    end
    if (self.phase=="native_air" or self.phase=="requested") and prior and prior.native.airborne and distance(n.step,prior.native.step)==1 then
        local dv=sub(prior.velocity,value.velocity)
        local measured=f(dv[2]/value.seconds)
        local across=f(math.sqrt(dv[1]^2+dv[3]^2))
        if across<f(.15) and measured>=3 and measured<=60 then
            if self.gravity_samples==0 or math.abs(f(measured-self.measured_gravity))<2 then
                self.measured_gravity=f(f(f(self.measured_gravity*self.gravity_samples)+measured)/(self.gravity_samples+1))
                self.gravity_samples=math.min(self.gravity_samples+1,16)
            else self.measured_gravity=measured;self.gravity_samples=1 end
        else self.gravity_samples=0;self.measured_gravity=0 end
    end
    self.previous=copy(value)
    return self.phase
end
return Takeoff
