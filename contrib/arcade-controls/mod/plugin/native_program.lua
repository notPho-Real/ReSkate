-- First native connection for the fixed controller layout. This module is
-- development-only until launch, balance and the remaining policies are wired.
-- It never enables the old C++ gameplay mode or fabricates native completion.
local LaunchInput = require("launch_input")
local PushInput = require("push_input")
local PhysicsInput = require("physics_input")
local Program = {}
Program.__index = Program

function Program.definition(controller)
    assert(type(controller) == "number" and controller % 1 == 0
        and controller >= 0 and controller <= 3, "an original controller is required")
    return {
        controller = controller,
        capture_buttons = 0x5000, capture_triggers = 1,
        gates = {positive_x=13057, negative_x=12800,
            positive_y=12800, negative_y=13057, trigger=31},
        control_order = {13,14,15,12,8,16,6,9,17,7},
        direction_order = {8,2,4,6,7,9,1,3},
        axis_projection = {axis="y",positive=12800,negative=13057,axis_multiplier=3,cross_multiplier=2},
        rules = {{
            action="kickflip", context="airborne", priority=0, window_ms=300,
            steps={{source="button", code=14, edge="press"}},
        },{
            action="kickflip",context="grounded",priority=0,window_ms=300,
            after_release=true,steps={{source="button",code=14,edge="press"}},
        },{
            action="select_held",context="grounded",priority=1,window_ms=150,
            decision_controls=0x10000,
            steps={{source="button",code=12,edge="press"}},
        }},
    }
end

function Program.new(input,board)
    assert(type(input) == "table" and type(input.program) == "function"
        and type(input.program_status) == "function" and type(input.program_press) == "function" and type(input.program_decide) == "function" and type(input.program_hold) == "function" and type(input.program_steps) == "function", "native input programs are unavailable")
    assert(type(board)=="table" and type(board.motion)=="function","native board observation is unavailable")
    return setmetatable({input=input,board=board,active=false,launch_input=nil,push_input=nil},Program)
end

function Program:start(controller)
    if self.active then return false, "the input program is already active" end
    local ok, why = self.input.program(Program.definition(controller))
    self.active = ok == true
    if self.active then
        local status=self:status()
        if not status then self.input.program(nil); return false,"native input ownership was lost" end
        self.physics_input=PhysicsInput.new(self.input.program_steps,status.physics_cursor)
        self.push_input=PushInput.new(self.input.program_press,self.input.program_hold,self.board.motion)
        self.launch_input=LaunchInput.new(self.input.program_press,self.input.program_decide,status.activation_cursor)
    end
    return ok, why
end

function Program:status()
    if not self.active then return nil end
    local receipt = self.input.program_status()
    if receipt == nil or not receipt.enabled then
        -- Focus, map or owner changes require explicit reacquisition. Never
        -- synthesize a fresh edge by reinstalling a held controller every frame.
        self.active = false
        self.launch_input=nil;self.push_input=nil;self.physics_input=nil
        return nil
    end
    return receipt
end

function Program:setup()
    local status=self:status()
    if not status or not self.launch_input then return "unknown" end
    local selection,why=self.launch_input:poll(status)
    if selection == nil then
        self:stop()
        return "unknown",why
    end
    return selection
end

function Program:physics()
    if not self:status() or not self.physics_input then return nil,"native input ownership was lost" end
    local rows,why,more=self.physics_input:poll()
    if not rows then self:stop() end
    return rows,why,more
end

function Program:poll()
    local selection,why=self:setup()
    if not self.active then return selection,why end
    if self.push_input then self.push_input:poll() end
    return selection,why
end

function Program:stop()
    -- Releasing is always idempotent and scoped to this plugin by the host.
    local ok, why = self.input.program(nil)
    if ok then self.active = false; self.launch_input=nil;self.push_input=nil;self.physics_input=nil end
    return ok, why
end

return Program
