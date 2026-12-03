-- Live Casper seed preparation reuses the existing generic native snapshot,
-- solver and idle-player readiness. It grants no input or physical authority.
local Policy=require("casper_balance")
local Pose=require("casper_pose")
local Seed={}
Seed.__index=Seed
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function finite(x) return type(x)=="number" and x==x and math.abs(x)<math.huge end
local function same(a,c)
    local n=c.native
    return a and a.episode==c.manual_episode and a.owner==n.owner_episode
        and a.stance==n.request_flags and a.pose==c.manual_pose
end
function Seed.new(animation)
    assert(type(animation.prepare_controlled)=="function" and type(animation.snapshot)=="function"
        and type(animation.forget)=="function","native pose preparation services required")
    return setmetatable({animation=animation,owned={}},Seed)
end
function Seed:release_except(keep)
    local failure
    for handle in self.owned do
        if not keep[handle] then
            local ok,why=pcall(self.animation.forget,handle)
            if ok then self.owned[handle]=nil else failure=failure or tostring(why) end
        end
    end
    self.cleanup_pending=failure
    return failure==nil,failure
end
function Seed:cancel()
    self.clips,self.receipt,self.origin,self.sample_step=nil,nil,nil,nil
    return self:release_except({})
end
function Seed:context(context)
    if self.cleanup_pending then
        local ok,why=self:cancel()
        if not ok then return false,why end
    end
    if not Policy.supported(context) then
        local ok,why=self:cancel()
        return false,if ok then "native balance is unavailable" else why
    end
    local n=context.native
    if not same(self.origin,context) then
        local ok,why=self:cancel()
        if not ok then return false,why end
        self.origin={episode=context.manual_episode,owner=n.owner_episode,
            stance=n.request_flags,pose=context.manual_pose,step=n.step,at=context.now}
    end
    if context.now<self.origin.at or later(self.origin.step,n.step) then
        self:cancel();return false,"native preparation clock changed"
    end
    if not self.animation.prepare_controlled() then return false,"native clip player is not idle or ready" end
    return true
end
function Seed:build(context)
    local handle,sample=self.animation.snapshot()
    if not handle then return nil,sample end
    self.owned[handle]=true
    local n,origin=context.native,self.origin
    local sampled=sample and tonumber(sample.sampled_at)
    local valid=sample and sample.sequence~="0" and sample.owner_episode==n.owner_episode
        and sample.step==n.step and later(n.step,origin.step)
        and finite(sampled) and sampled%1==0 and sampled>=0 and sampled<=9007199254740991
        and sampled<=context.now and finite(sample.age) and sample.age>=0 and sample.age<.15
        and sample.age*1000<context.now-origin.at
    if not valid then
        local keep={}
        if self.clips then
            for _,name in {"entry","flip_exit","direct_exit"} do keep[self.clips[name].handle]=true end
        end
        self:release_except(keep)
        return nil,"pose does not follow this supported balance episode"
    end
    local clips,why=Pose.build(self.animation,handle)
    if not clips then
        local ok,release_why=pcall(self.animation.forget,handle)
        if ok then self.owned[handle]=nil else self.cleanup_pending=tostring(release_why) end
        return nil,why or self.cleanup_pending
    end
    local keep={}
    for _,name in {"entry","flip_exit","direct_exit"} do
        local selected=clips[name].handle
        self.owned[selected]=true;keep[selected]=true
    end
    local released,release_why=self:release_except(keep)
    self.clips,self.receipt=clips,sample
    if not released then return nil,release_why end
    return clips,sample
end
function Seed:poll(context)
    local ready,why=self:context(context)
    if not ready then return nil,why end
    if self.clips then return self.clips,self.receipt end
    -- Retry on a new original step, without adding a gameplay delay. Bound
    -- repeated unavailable reads below the shared 20/s animation budget.
    if self.sample_step==context.native.step then return nil,"native pose preparation is pending" end
    if not self.sample_window or context.now<self.sample_window or context.now-self.sample_window>=1000 then
        self.sample_window=context.now;self.sample_count=0
    end
    if self.sample_count>=16 then return nil,"native pose discovery budget is exhausted" end
    self.sample_step=context.native.step;self.sample_count+=1
    return self:build(context)
end
function Seed:entry(context)
    local ready,why=self:context(context)
    if not ready then return nil,why end
    -- Reauthor at actual admission: the first supported pose can still be
    -- finishing a push. A cached earlier foot angle cannot seed the entry.
    return self:build(context)
end
return Seed
