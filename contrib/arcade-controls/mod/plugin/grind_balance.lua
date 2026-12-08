-- Grind policy follows original native rail samples, including unrequested
-- coping entry. Dynamics use the retained Model's 240 Hz grind coefficients.
-- A meter is never used as evidence that native rail support exists.
local Grind={}
Grind.__index=Grind
local function rail(n)
    return n and n.valid and n.rail_family and not n.airborne
        and n.state>=400 and n.state<500
end
function Grind.new() return setmetatable({},Grind) end
function Grind:stop()
    self.owner=nil;self.at=nil;self.step=nil;self.view=nil
    self.position=0;self.velocity=0;self.elapsed=0;self.fatigue=0;self.remainder=0
    self.failed=false;self.requested=false
end
function Grind:sample(row)
    local n=row.context
    if not rail(n) then self:stop();return end
    if self.owner~=n.owner_episode or not self.at or row.at-self.at>150 then
        self:stop();self.owner=n.owner_episode
    end
    if self.step==n.step then return end
    self.at=row.at;self.step=n.step
    local input=row.input
    if not input or not input.known or input.at>row.at or row.at-input.at>150 then
        self.view=nil;return
    end
    if not self.failed then
        local raw=input.left_x or 0
        local magnitude=math.abs(raw)
        local correction=if magnitude<=7849 then 0 else
            (if raw<0 then -1 else 1)*math.min(1,(magnitude-7849)/((if raw<0 then 32768 else 32767)-7849))
        self.remainder+=row.seconds
        local h=1/240
        while self.remainder+1e-7>=h do
            self.remainder-=h
            self.elapsed+=h;self.fatigue=math.min(1,self.fatigue+.08*h)
            local d=self.fatigue
            local wave=.65+.25*math.sin(self.elapsed*.9+.001)+.10*math.sin(self.elapsed*1.7+.001)
            local edge=math.max(0,math.abs(self.position)-.6)
            local push=wave*.20*(1+6*.85*d)
            local damping=2.5+d*(.65-2.5)
            local authority=1.8*(1-d*(1-.45))
            self.velocity+=h*(push-damping*self.velocity+authority*correction+edge*self.position*(.5+d))
            self.position+=h*self.velocity
            if math.abs(self.position)>=1 then
                self.position=math.clamp(self.position,-1,1);self.failed=true;break
            end
        end
    end
    self.view={valid=true,active=true,position=self.position,velocity=self.velocity,
        limit=1,trick="Grind",supported=true}
end
function Grind:snapshot(frame,now)
    if not self.view or not frame or frame.owner_episode~=self.owner
        or frame.state<400 or frame.state>=500 or frame.airborne
        or now<self.at or now-self.at>150 then return nil end
    return table.clone(self.view)
end
function Grind:finish_if_needed(frame,now,wipeout)
    if not self.failed or self.requested or not self:snapshot(frame,now) then return end
    -- Recheck the current local rail owner before the existing bounded impact
    -- API. Spend this endpoint once; a refused request is diagnostic, not retry.
    self.requested=true
    return wipeout(2.5)
end
return Grind
