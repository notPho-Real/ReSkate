-- Setup selection is plugin policy. The native dispatcher must independently
-- validate and consume the original trigger before supplying a setup receipt.
-- This module never launches an actor, edits stance, or creates an input edge.
local Setup = {}
Setup.__index = Setup
local pressure_hold_ms = 200

local function later(a, b)
    if a == b then return false end
    if #a ~= #b then return #a > #b end
    return a > b
end
local function same_generation(a, b)
    return a.owner == b.owner and a.contact == b.contact and a.action == b.action
end
local function fresh(native, now)
    return native.required and native.valid and native.owner ~= "0"
        and native.contact ~= "0" and native.action ~= "0" and native.step ~= "0"
        and now >= native.sampled_at and now - native.sampled_at <= 150
end
local function setup_context(context)
    return context == "ground" or context == "balance" or context == "rail"
end
local function clear_press(self)
    self.press_sequence, self.pressed_at, self.down = "0", 0, false
end
function Setup:reset()
    self.base, self.launch = "normal", "unknown"
    self.context, self.owner, self.cursor = "unknown", "0", "0"
    self.epoch_at, self.now, self.clocked, self.ready = 0, 0, false, false
    self.flight = nil
    clear_press(self)
end
function Setup.new()
    local self = setmetatable({}, Setup)
    self:reset()
    return self
end
function Setup:sample(now, trigger, frame)
    local sequence = trigger.sequence
    local native = frame.native
    if not frame.enabled or not fresh(native, now) or (self.clocked and now < self.now) then
        self:reset()
        self.cursor = sequence
        return
    end
    if self.owner ~= "0" and self.owner ~= native.owner then
        self:reset()
        self.cursor, self.owner, self.epoch_at = sequence, native.owner, now
    end
    if self.owner == "0" then self.owner, self.epoch_at = native.owner, now end
    self.now, self.clocked = now, true
    local eligible = setup_context(frame.context) and not native.airborne
    local air = frame.context == "air" and native.airborne
    if not eligible and not air then
        self.base, self.launch = "normal", "unknown"
        clear_press(self)
        self.cursor, self.context, self.epoch_at, self.ready = sequence, frame.context, now, false
        return
    end
    self.ready = true
    if air then
        if self.launch ~= "unknown" then
            if not self.flight then
                self.flight = {native.episode, native.departure}
            elseif self.flight[1] ~= native.episode or self.flight[2] ~= native.departure then
                self.launch = "unknown"
                clear_press(self)
            end
        end
        if self.launch == "unknown" or sequence ~= self.press_sequence then
            self.cursor = sequence
            clear_press(self)
        end
    elseif self.context ~= frame.context and self.context ~= "unknown" then
        clear_press(self)
        self.cursor, self.epoch_at = sequence, now
        if self.context == "air" then self.launch, self.flight = "unknown", nil end
    end
    self.context = frame.context
    if trigger.owner ~= "setup" or trigger.channel ~= 0 or not trigger.press_valid then
        if sequence == self.press_sequence then clear_press(self) end
        if later(sequence, self.cursor) then self.cursor = sequence end
        return
    end
    if later(sequence, self.cursor) then
        self.cursor = sequence
        if not eligible or trigger.context ~= frame.context or trigger.at < self.epoch_at
            or trigger.at > now or not fresh(trigger.native, trigger.at)
            or not same_generation(trigger.native, native) then
            clear_press(self)
            return
        end
        self.press_sequence, self.pressed_at, self.down = sequence, trigger.at, true
    end
    if sequence ~= self.press_sequence or not self.down then return end
    if trigger.released then
        if not trigger.release_valid or not later(trigger.release_sequence, sequence)
            or trigger.release_at < self.pressed_at or trigger.release_at > now then
            clear_press(self)
            return
        end
        if trigger.release_at - self.pressed_at < pressure_hold_ms then
            self.base = if self.base == "nollie" then "normal" else "nollie"
        end
        clear_press(self)
    end
end
function Setup:desired_setup(a_held)
    if not self.ready then return "unknown" end
    if self.context == "air" then return "normal" end
    if self.down then
        if self.now - self.pressed_at >= pressure_hold_ms then return "pressure" end
        if a_held then return if self.base == "nollie" then "normal" else "nollie" end
    end
    return self.base
end
function Setup:desired(a_held)
    if not self.ready then return "unknown" end
    if self.launch ~= "unknown" then return self.launch end
    return self:desired_setup(a_held)
end
function Setup:decision(a_held)
    local deadline=0
    if self.launch == "unknown" and self.down and self.now-self.pressed_at < pressure_hold_ms then
        deadline=self.pressed_at+pressure_hold_ms
    end
    return self:desired(a_held),deadline
end
function Setup:freeze_launch(released_at, selected)
    if not self.ready or released_at ~= self.now or self.launch ~= "unknown"
        or not setup_context(self.context) then return false end
    self.launch = if selected and selected ~= "unknown" then selected else self:desired(true)
    self.flight = nil
    return true
end
function Setup:cancel_launch()
    self.launch, self.flight = "unknown", nil
end
function Setup:landed()
    self:cancel_launch()
    clear_press(self)
end
return Setup
