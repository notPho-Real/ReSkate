-- Casper's gameplay clock, using the SDK's existing owned clip player.
-- The caller supplies original physics rows and independently admitted Manual
-- support. Returned drag/credit proposals are not native writes or score events.
local Policy=require("casper_balance")
local Phase={}
Phase.__index=Phase
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function finite(x) return type(x)=="number" and x==x and math.abs(x)<math.huge end
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function next_id(value)
    for i=#value,1,-1 do
        local digit=tonumber(value:sub(i,i))
        if digit<9 then return value:sub(1,i-1)..tostring(digit+1)..string.rep("0",#value-i) end
    end
    return "1"..string.rep("0",#value)
end
local tau=f(6.283185307179586)
local function remainder(x,period)
    local quotient=x/period
    local integral=math.floor(quotient)
    local part=quotient-integral
    if part>.5 or (part==.5 and integral%2~=0) then integral+=1 end
    return f(x-integral*period)
end
local function smooth(x)
    x=math.clamp(x,0,1)
    return f(f(x*x)*f(3-f(2*x)))
end
local function range_sample(balance,seconds,range)
    local b=math.clamp(balance,-1,1)
    local edge=smooth(f(f(math.abs(b)-f(.55))/f(.45)))
    local phase=f(remainder(seconds,4)*tau)
    local sway=f(f(f(range.idle_amplitude or 0)*f(1-edge))*f(math.sin(f(phase*f(.75)))))
    local shake=f(f(f(range.edge_amplitude or 0)*edge)*f(math.sin(f(phase*f(4.5)))))
    return math.clamp(f(f(b+sway)+shake),-1,1)
end
function Phase.new(animation)
    for _,name in {"begin_controlled","step_controlled","controlled_frame","end_controlled","join","forget"} do
        assert(type(animation[name])=="function","owned animation service required: "..name)
    end
    return setmetatable({animation=animation,phase="manual",drag=Policy.new_drag(),
        elapsed=0,at=0,turn=0,range_weight=0,motion_time=0,finish_wait=0},Phase)
end
function Phase:cancel()
    local ticket,joined=self.ticket,self.joined
    self.clip,self.context=nil,nil
    self.phase="manual";self.elapsed=0;self.at=0;self.turn=0
    self.range_weight=0;self.motion_time=0;self.finish_wait=0;self.credited=false
    self.drag:reset()
    -- Keep the original-step receipt across cancellation and OFF/ON.
    local stopped,why=true,nil
    if ticket then stopped,why=pcall(self.animation.end_controlled,ticket) end
    if stopped then self.ticket=nil end
    local released,release_why=true,nil
    -- A failed stop retains both the native ticket and its joined clip. The
    -- next explicit cleanup can retry; a fresh trick cannot hide the owner.
    if stopped and joined then released,release_why=pcall(self.animation.forget,joined) end
    if stopped and released then self.joined=nil end
    self.cleanup_pending=if not stopped then tostring(why)
        elseif not released then tostring(release_why) else nil
    if self.cleanup_pending then error(self.cleanup_pending) end
end
function Phase:display_turn()
    if (self.phase=="flip_exit" or self.phase=="direct_exit") and self.duration>0 then
        return f(self.turn*f(1-smooth(f(self.elapsed/f(self.duration*f(.9))))))
    end
    return self.turn
end
function Phase:observe(context)
    if self.phase=="manual" then return nil end
    local old,n=self.context,context.native
    if not Policy.supported(context) or context.manual_episode~=old.manual_episode
        or n.owner_episode~=old.native.owner_episode or context.manual_pose~=old.manual_pose
        or n.request_flags~=old.native.request_flags or later(old.native.step,n.step) then
        self:cancel();return nil
    end
    local frame=self.animation.controlled_frame(self.ticket)
    if not frame then self:cancel() end
    return frame
end
-- A pending entry may refresh its live pose/proportions before any original
-- step advances it. The same native ticket remains exclusively owned.
function Phase:refresh_pending_entry(context,clips)
    if self.phase~="entry" or self.elapsed~=0 or self.at~=0 or not self:observe(context) then return false end
    local entry=clips.entry
    if not entry or not entry.handle or not finite(entry.duration) or entry.duration<=0
        or entry.frames<=0 or entry.joints<=0 then return false end
    if not self.animation.step_controlled(self.ticket,entry.handle,0,0) then self:cancel();return false end
    self.clips=clips;self.clip=entry.handle;self.duration=f(entry.duration)
    return true
end
function Phase:request(context,request,clips)
    if self.cleanup_pending then return false,"cleanup_pending" end
    local chosen,result=Policy.select(self.phase,context,request,clips)
    if not chosen then return false,result end
    if chosen=="manual" then self:cancel();return true end
    local metadata=clips[chosen]
    local handle=metadata.handle
    if not handle then return false,"unsupported" end
    local next_clip=handle
    if chosen~="entry" then
        if not self:observe(context) then return false,"cancelled" end
        -- Existing native clip joining preserves the incoming rendered pose.
        local prepared,joined=pcall(self.animation.join,handle,self.clips.entry.handle,self.at)
        -- A refused authored exit must leave the current supported hold intact,
        -- matching the retained native phase builder's exception boundary.
        if not prepared or not joined then return false,"unsupported" end
        next_clip=joined
    end
    if chosen=="entry" then
        self:cancel()
        self.ticket=self.animation.begin_controlled(next_clip,{blend=.15,at=0})
        if not self.ticket then return false,"unsupported" end
    elseif not self.animation.step_controlled(self.ticket,next_clip,0,self.turn) then
        self.animation.forget(next_clip);self:cancel();return false,"unsupported"
    end
    if self.joined then self.animation.forget(self.joined) end
    self.joined=if chosen=="entry" then nil else next_clip
    self.clip=next_clip;self.clips=clips;self.duration=f(metadata.duration)
    self.phase=chosen;self.elapsed=0;self.at=0;self.range_weight=0;self.motion_time=0
    self.finish_wait=0;self.credited=false;self.drag:reset()
    self.context=table.clone(context);self.context.native=table.clone(context.native)
    return true
end
local function acknowledged(frame,at)
    return frame and frame.sequence~="0" and frame.current_clip and frame.at+1e-5>=at
end
function Phase:step(context,seconds,velocity,surface)
    local frame=self:observe(context)
    if not frame then return {} end
    for i=1,3 do
        if not finite(velocity[i]) or math.abs(velocity[i])>=1000 then self:cancel();return {} end
    end
    if math.abs(velocity[2])>=f(.3) then self:cancel();return {} end
    local n=context.native
    if not later(n.step,self.context.native.step) then return {} end
    seconds=f(seconds)
    if not finite(seconds) or seconds<f(.005) or seconds>f(.04) then self:cancel();return {} end
    local previous=self.previous
    local same=previous and previous.owner_episode==n.owner_episode
    if same and (later(previous.step,n.step) or n.sampled_at<previous.sampled_at) then
        self:cancel();return {}
    end
    if same and previous.step==n.step then
        for _,key in {"sampled_at","contact_revision","action_revision","mode_revision",
            "state","mode","contacts","request_flags"} do
            if previous[key]~=n[key] then self:cancel();return {} end
        end
        if self.previous_seconds~=seconds then self:cancel() end
        return {}
    end
    if not same or n.step~=next_id(previous.step) or n.sampled_at-previous.sampled_at>150 then self.drag:reset() end
    self.previous=table.clone(n);self.previous_seconds=seconds
    self.elapsed=f(self.elapsed+seconds)
    if self.phase=="entry" or self.phase=="hold" then self.elapsed=math.min(self.elapsed,f(.3)) end
    if self.elapsed>=self.duration then
        if not acknowledged(frame,self.duration) then
            self.finish_wait=f(self.finish_wait+seconds)
            if self.finish_wait>f(.15) then self:cancel();return {} end
            self.elapsed=self.duration;self.at=self.duration
            if not self.animation.step_controlled(self.ticket,self.clip,self.at,self:display_turn()) then self:cancel() end
            return {}
        end
        local performed=if self.phase=="flip_exit" then "casper_flip" else nil
        self:cancel();return {performed=performed}
    end
    if self.phase=="entry" and self.elapsed>=f(.3) then self.phase="hold" end
    if self.phase=="hold" and (context.spin_direction==-1 or context.spin_direction==1) then
        self.turn=remainder(f(self.turn+f(f(context.spin_direction*f(tau/f(.75)))*seconds)),tau)
    end
    self.at=self.elapsed
    local range=self.clips.range
    if self.phase=="hold" and range and range.finish>range.start then
        self.range_weight=math.min(1,f(self.range_weight+f(seconds/f(.1))))
        self.motion_time=f((f(self.motion_time+seconds))%4)
        local animated=range_sample(context.balance,self.motion_time,range)
        local alpha=f(f(f(animated*self.range_weight)+1)*f(.5))
        self.at=f(f(range.start)+f(f(range.finish-range.start)*alpha))
    end
    if not self.animation.step_controlled(self.ticket,self.clip,self.at,self:display_turn()) then
        self:cancel();return {}
    end
    if self.phase=="direct_exit" then return {} end
    local performed,held_seconds=nil,0
    if self.phase=="hold" and acknowledged(frame,f(.3)) then
        if not self.credited then performed="casper";self.credited=true end
        held_seconds=seconds
    end
    local speed=f(math.sqrt(velocity[1]*velocity[1]+velocity[3]*velocity[3]))
    local change=self.drag:step(seconds,speed,Policy.friction(n,surface))
    local x,z=0,0
    if change<0 and speed>0 then x=f(f(velocity[1]/speed)*change);z=f(f(velocity[3]/speed)*change) end
    return {admitted=true,x=x,z=z,performed=performed,held_seconds=held_seconds}
end
return Phase
