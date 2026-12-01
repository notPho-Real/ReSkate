local calls, reads, accepted = {}, 0, true
local receipt={enabled=true,activation_cursor="0",physics_cursor={session="1",epoch="1",after="0"}}
local api = {
    program = function(definition)
        table.insert(calls, {definition=definition})
        if not accepted then return false, "another native action session is active" end
        return true
    end,
    program_status = function() reads += 1; return receipt end,
    program_press = function() return nil end,
    program_decide = function() error("no physical command") end,
    program_hold = function() return true end,
    program_end_balance = function() error("no endpoint") end,
    program_steps = function() return nil end,
}
local instance = Program.new(api,{motion=function() return nil end})
assert(instance:status() == nil and reads == 0)
accepted = false
local ok, why = instance:start(0)
assert(not ok and why == "another native action session is active" and not instance.active)
accepted = true
assert(instance:start(2))
local definition = calls[#calls].definition
assert(definition.controller == 2 and definition.capture_buttons == 0x5000)
assert(definition.capture_triggers == 1 and definition.rules[1].action == "kickflip")
assert(definition.rules[1].context == "airborne" and definition.rules[1].window_ms == 300)
assert(definition.rules[1].steps[1].code == 14 and definition.gates.trigger == 31)
assert(definition.rules[2].after_release and definition.rules[3].action=="select_held" and definition.rules[3].decision_controls==0x10000)
assert(definition.axis_projection.axis=="y" and definition.axis_projection.positive==12800
    and definition.axis_projection.negative==13057 and definition.axis_projection.axis_multiplier==3
    and definition.axis_projection.cross_multiplier==2)
assert(#definition.rules==7 and definition.balance.acquisition_ms==1200)
assert(definition.rules[4].action=="balance_rear" and definition.rules[4].context=="grounded")
assert(definition.rules[5].action=="balance_front" and definition.rules[6].context=="airborne")
assert(definition.rules[4].opposed_axis and definition.rules[4].inclusive_boundary)
assert(definition.control_order[1] == 13 and definition.control_order[2] == 14)
local count = #calls
assert(not instance:start(2) and #calls == count)
receipt = {enabled=true, delivery="requested", requests="1", action_ticket="9007199254740993"}
assert(instance:status() == receipt and receipt.delivery == "requested")
receipt = nil
assert(instance:status() == nil and not instance.active)
assert(instance:status() == nil and #calls == count, "no automatic held-input replay after cancellation")
assert(instance:stop() and calls[#calls].definition == nil)
assert(instance:stop(), "disable is idempotent")
for _, controller in {-1,4,0.5,0/0,math.huge,"0"} do
    assert(not pcall(Program.definition,controller))
end
local first, second = Program.definition(0), Program.definition(0)
first.rules[1].action = "unrelated"
assert(second.rules[1].action == "kickflip", "callers do not share mutable definitions")
assert(not pcall(Program.new,{}))
print("Native program binding and cancellation checks passed")
