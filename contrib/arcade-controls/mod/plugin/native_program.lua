-- First native connection for the fixed controller layout. This module is
-- development-only until launch, balance and the remaining policies are wired.
-- It never enables the old C++ gameplay mode or fabricates native completion.
local SetupInput = require("setup_input")
local Program = {}
Program.__index = Program

function Program.definition(controller)
    assert(type(controller) == "number" and controller % 1 == 0
        and controller >= 0 and controller <= 3, "an original controller is required")
    return {
        controller = controller,
        capture_buttons = 0x4000, capture_triggers = 1,
        gates = {positive_x=13057, negative_x=12800,
            positive_y=12800, negative_y=13057, trigger=31},
        control_order = {13,14,15,12,8,16,6,9,17,7},
        direction_order = {8,2,4,6,7,9,1,3},
        rules = {{
            action="kickflip", context="airborne", priority=0, window_ms=300,
            steps={{source="button", code=14, edge="press"}},
        }},
    }
end

function Program.new(input)
    assert(type(input) == "table" and type(input.program) == "function"
        and type(input.program_status) == "function" and type(input.program_press) == "function", "native input programs are unavailable")
    return setmetatable({input=input, active=false, setup_input=SetupInput.new(input.program_press)}, Program)
end

function Program:start(controller)
    if self.active then return false, "the input program is already active" end
    local ok, why = self.input.program(Program.definition(controller))
    self.active = ok == true
    if self.active then self.setup_input:poll(false) end
    return ok, why
end

function Program:status()
    if not self.active then return nil end
    local receipt = self.input.program_status()
    if receipt == nil or not receipt.enabled then
        -- Focus, map or owner changes require explicit reacquisition. Never
        -- synthesize a fresh edge by reinstalling a held controller every frame.
        self.active = false
        self.setup_input:reset()
        return nil
    end
    return receipt
end

function Program:setup()
    if not self.active then return "unknown" end
    local press = self.input.program_press(12)
    local held = press ~= nil and press.sequence ~= "0" and not press.released
    return self.setup_input:poll(held)
end

function Program:stop()
    -- Releasing is always idempotent and scoped to this plugin by the host.
    local ok, why = self.input.program(nil)
    if ok then self.active = false; self.setup_input:reset() end
    return ok, why
end

return Program
