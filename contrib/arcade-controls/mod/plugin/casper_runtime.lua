-- Connect the existing Casper policies to owned native services. Original
-- physics rows drive animation time; neither UI cadence nor model drag writes
-- native motion. The governing Manual remains the only balance owner.
local Policy=require("casper_balance")
local Input=require("casper_input")
local Phase=require("casper_phase")
local Seed=require("casper_seed")
local Runtime={}
Runtime.__index=Runtime
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function context(native,now,balance,view,original)
    local controls=original and original.controls
    return {native=native or {valid=false},now=now or 0,
        enabled=original and original.known and controls and controls.available,
        manual_episode=if balance then balance.episode else "0",
        manual_input_sequence=if balance then balance.input_sequence else "0",
        manual_pose=if balance and balance.direction>0 then "nose_manual" else "manual",
        manual_admitted=balance and balance.supported and balance.holding,
        balance_active=view and view.active,balance=if view then view.position else 0,
        competing_owner=balance and balance.releasing,
        ollie=controls and controls.available and bit32.band(controls.buttons,0x1330)~=0}
end
function Runtime.new(api,animation,cursor)
    assert(type(api.program_resistance)=="function","native supported resistance is unavailable")
    return setmetatable({api=api,seed=Seed.new(animation),phase=Phase.new(animation),
        input=Input.new(api.program_press,cursor),credits={},custom_points=0,custom_actions=0,hold_fraction=0},Runtime)
end
function Runtime:withdraw()
    -- Attempt every cleanup even when one native service throws. Keep the
    -- animation/cache owners available for an explicit unload/OFF retry.
    local first
    local function attempt(call)
        local ok,why=pcall(call)
        if not ok then first=first or tostring(why) end
    end
    if self.drag then
        attempt(function()
            local ok,why=self.api.program_resistance(nil)
            assert(ok,why);self.drag=nil
        end)
    end
    if self.reserved then
        attempt(function()
            -- The native balance may already have ended. Its old reservation
            -- cannot affect a successor and expires independently.
            self.api.program_hold("balance_input",false,{input_sequence=self.reserved})
            self.reserved=nil
        end)
    end
    attempt(function() self.phase:cancel() end)
    if not self.phase.ticket then
        attempt(function()
            local ok,why=self.seed:cancel();assert(ok,why)
        end)
    end
    self.prepared=nil;self.hold_episode=nil
    if first then error(first) end
end
function Runtime:stop()
    self.input:cancel()
    self:withdraw()
end
function Runtime:sample(row,view)
    if self.phase.phase=="manual" then return end
    local native=row.context
    -- Entry was admitted at the current controller publication; queued older
    -- physics does not belong to the new phase.
    local origin=self.phase.context.native
    if native.owner_episode==origin.owner_episode and not later(native.step,origin.step) then return end
    local c=context(native,row.at,row.balance,view,row.input)
    c=self.input:observe_controls(c,self.phase.phase,row.input)
    c.playback_available=true
    if not row.motion or not row.motion.known then self:withdraw();return end
    local result=self.phase:step(c,row.seconds,row.motion.velocity)
    if result.performed=="casper" or (result.performed=="casper_flip" and self.hold_episode==c.manual_episode) then
        -- These are the retained custom-model points. Native score observation
        -- and settlement remain independent; this never writes a native score.
        self.custom_points+=if result.performed=="casper" then 250 else 500
        self.custom_actions+=1;self.hold_fraction=0
        self.hold_episode=if result.performed=="casper" then c.manual_episode else nil
        table.insert(self.credits,{performed=result.performed,seconds=0,
            owner_episode=native.owner_episode,balance_episode=c.manual_episode,step=native.step})
        if #self.credits>5 then table.remove(self.credits,1) end
    end
    if (result.held_seconds or 0)>0 and self.hold_episode==c.manual_episode then
        self.hold_fraction+=result.held_seconds*100
        local points=math.floor(self.hold_fraction+1e-5)
        self.custom_points+=points;self.hold_fraction-=points
        local last=self.credits[#self.credits]
        if last and last.performed=="casper" then last.seconds+=result.held_seconds end
    end
    if self.phase.phase=="manual" then self:withdraw() end
end
function Runtime:poll(status,prefix,view)
    -- A client action read can miss correlation between original publications.
    -- Retain only an already owned phase backed by recent original physics;
    -- this path advances no animation, claims no input and renews no writer.
    local phase=self.phase
    local prior_native=phase.context and phase.context.native
    if prior_native and phase.previous and phase.previous.owner_episode==prior_native.owner_episode
        and not later(prior_native.step,phase.previous.step) then prior_native=phase.previous end
    local balance=status.balance
    local original=prefix and prefix.capture
    local controls=original and original.controls
    local now=prefix and prefix.observed_at
    local held=if prior_native and now then context(prior_native,now,balance,view,original) else nil
    local captured_native=original and original.context
    local captured_agrees=not captured_native or not captured_native.valid
        or (held and captured_native.owner_episode==prior_native.owner_episode
            and captured_native.request_flags==prior_native.request_flags
            and Policy.supported(context(captured_native,now,balance,view,original)))
    if phase.phase~="manual" and prefix and prefix.current and not prefix.current.valid
        and prior_native and phase.context and prior_native.valid
        and prior_native.owner_episode==phase.context.native.owner_episode
        and prior_native.request_flags==phase.context.native.request_flags
        and held and Policy.supported(held) and captured_agrees
        and original and original.known and controls and controls.available
        and original.at<=now and now-original.at<=150
        and bit32.band(controls.buttons,0x1330)==0
        and balance and balance.holding and balance.supported and not balance.releasing
        and balance.episode==phase.context.manual_episode
        and balance.input_sequence==phase.context.manual_input_sequence
        and (balance.direction>0)==(phase.context.manual_pose=="nose_manual")
        and view and view.active and phase.animation.controlled_frame(phase.ticket) then
        return true
    end
    local c=context(prefix and prefix.current,prefix and prefix.observed_at,
        status.balance,view,prefix and prefix.capture)
    local prior=self.phase.phase
    local controls
    c,controls=self.input:observe_controls(c,prior,prefix and prefix.capture)
    if prior~="manual" then self.phase:observe(c) end
    if self.phase.phase=="manual" then
        if prior~="manual" or not Policy.supported(c) then self:withdraw() end
        self.prepared,self.preparation_why=self.seed:poll(c)
    else self.prepared=self.seed.clips end
    if self.seed.cleanup_pending then error(self.seed.cleanup_pending) end
    c.playback_available=self.prepared~=nil
    -- Consume rotation edges before ordinary setup/Pivot arbitration, including
    -- a press released between two client polls. Never replay a held trigger.
    if prefix and prefix.tail then
        local ok,why=self.input:claim_triggers(c,prior,prefix,controls.reserve_controls)
        if not ok then return false,why end
        local request,input_why=self.input:poll(c,self.phase.phase,prefix.tail)
        if input_why then return false,input_why end
        if request then
            local clips=self.prepared
            if self.phase.phase=="manual" then clips=self.seed:entry(c) end
            local admitted,why=false,"native pose is unavailable"
            if clips then admitted,why=self.phase:request(c,request,clips) end
            if not admitted then
                self.last_refusal=why
                self:withdraw()
                return true
            end
            self.prepared=clips
        end
    end
    local ready=Policy.supported(c) and self.prepared~=nil
    if ready then
        local ok,why=self.api.program_hold("balance_input",true,{input_sequence=c.manual_input_sequence})
        if not ok then self.last_refusal=why;self:withdraw();return true end
        self.reserved=c.manual_input_sequence
    elseif self.reserved then self:withdraw() end
    local active=self.phase.phase~="manual" and self.phase.phase~="direct_exit"
    if active then
        local request=Policy.resistance_request(c)
        if not request then self:withdraw();return true end
        request.animation_ticket=self.phase.ticket
        local ok,why=self.api.program_resistance(request)
        if not ok then self.last_refusal=why;self:withdraw();return true end
        self.drag=true
    elseif self.drag then
        local ok,why=self.api.program_resistance(nil)
        if not ok then return false,why end
        self.drag=nil
    end
    return true
end
return Runtime
