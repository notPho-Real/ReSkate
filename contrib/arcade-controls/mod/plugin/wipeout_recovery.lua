-- A wipeout ends native ownership. Resume only after a fresh, neutral,
-- same-owner grounded interval; never carry held inputs into a new session.
local Recovery={}
Recovery.__index=Recovery
function Recovery.new() return setmetatable({},Recovery) end
function Recovery:cancel() self.armed=nil;self.since=nil;self.last_step=nil;self.last_at=nil end
function Recovery:arm(reason,owner)
    self:cancel()
    -- Input permission can disappear before the physics callback reports
    -- the fall, or just after the first successful recovery.
    local recoverable=reason=="native physics reported a wipeout"
        or reason=="original controller input is no longer permitted"
    if recoverable and owner and owner~="0" then
        self.armed=owner
    end
end
function Recovery:ready(now,allowed,frame,pad)
    if not self.armed then return false end
    -- This is an observer epoch, not a persistent rider identity. Wipeout
    -- invalidation advances it. Requalify the current local observation from
    -- zero; map/unload/Disable still revoke recovery in the entry point.
    if frame and frame.owner_episode~=self.armed then
        self.since=nil;self.last_step=nil;self.last_at=nil
        if frame.owner_episode and frame.owner_episode~="0" then self.armed=frame.owner_episode end
        return false
    end
    local neutral=allowed and frame and pad and frame.state==100 and not frame.airborne
        and frame.sampled_at<=now and now-frame.sampled_at<=150
        and bit32.band(frame.wheel_contacts,0xc000)==0xc000
    if neutral then
        for _,held in pad.buttons do if held then neutral=false end end
        for _,axis in {"left_x","left_y","right_x","right_y"} do
            if type(pad[axis])~="number" or math.abs(pad[axis])>.15 then neutral=false end
        end
        if pad.left_trigger>.05 or pad.right_trigger>.05 then neutral=false end
    end
    if not neutral then self.since=nil;self.last_step=nil;self.last_at=nil;return false end
    if self.last_at and (now<self.last_at or now-self.last_at>150) then self.since=nil end
    self.last_at=now
    if self.last_step==frame.step then return false end
    self.last_step=frame.step
    self.since=self.since or now
    if now-self.since<500 then return false end
    self:cancel();return true
end
return Recovery
