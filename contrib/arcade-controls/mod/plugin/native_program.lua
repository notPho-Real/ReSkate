-- First native connection for the fixed controller layout. This module is
-- development-only until remaining gameplay policies and native acceptance are complete.
-- It never enables the old C++ gameplay mode or fabricates native completion.
local LaunchInput = require("launch_input")
local PushInput = require("push_input")
local PhysicsInput = require("physics_input")
local BalanceInput = require("balance_input")
local BalanceHud = require("balance_hud")
local GrindBalance = require("grind_balance")
local BalanceTurnInput = require("balance_turn_input")
local CasperRuntime = require("casper_runtime")
local Selection = require("selection")
local CameraInput = require("camera_input")
local VertInput = require("vert_input")
local WallplantInput = require("wallplant_input")
local WallplantPose = require("wallplant_pose")
local Program = {}
Program.__index = Program

function Program.definition(controller)
    assert(type(controller) == "number" and controller % 1 == 0
        and controller >= 0 and controller <= 3, "an original controller is required")
    local definition = {
        controller = controller, observe_motion = true, observe_contacts = true,
        -- D-pad directions belong to trick selection and balance. Preserve
        -- them in original history, but never also deliver stock marker/menu
        -- actions while this control layout owns the controller.
        capture_buttons = 0xf30f, capture_triggers = 3, capture_axes = 12,
        gates = {positive_x=13057, negative_x=12800,
            positive_y=12800, negative_y=13057, trigger=31},
        control_order = {13,14,15,12,8,16,6,9,17,7},
        direction_order = {8,2,4,6,7,9,1,3},
        axis_projection = {axis="y",positive=12800,negative=13057,axis_multiplier=3,cross_multiplier=2},
        balance={acquisition_ms=1200,air_request_ms=700,airborne_retention_ms=500,
            entry_cancel_buttons=0xf030,cancel_buttons=0x9030,
            entry_cancel_triggers=3,cancel_triggers=0},
        support_turn={waiting_ms=1500,publication_ms=150,direct_control=17},
        balance_input={prefix=14,control=15,window_ms=300,cancel_controls=0x1330},
        -- Native left-stick body spin: no angular-velocity writer. Ground
        -- preparation reserves neutral only after the existing chord window.
        -- Original takeoff admits held rotation immediately; landing retires it.
        air_sticks={
            {control=8,x=-31783,y=0,prepare_control=12,preparation_ms=250,
                neutral_delay_ms=120,cancel_controls=0x30230},
            {control=9,x=31783,y=0,prepare_control=12,preparation_ms=250,
                neutral_delay_ms=120,cancel_controls=0x30130},
        },
        rules = {{
            action="select_held",context="grounded",priority=1,window_ms=150,
            decision_controls=0x10000,
            steps={{source="button",code=12,edge="press"}},
        }},
    }
    table.insert(definition.rules,{
        action="ollie",context="rail",priority=1,window_ms=500,
        steps={{source="button",code=12,edge="press"}},
    })
    local directions={[0]="none",[1]="down_left",[2]="down",[3]="down_right",
        [4]="left",[6]="right",[7]="up_left",[8]="up",[9]="up_right"}
    for _,direction in {0,1,2,3,4,6,7,8,9} do
        local action=if direction==0 then "kickflip" else Selection.named("flip",directions[direction],1)
        assert(action,"missing existing directional flip binding")
        for _,context in {"airborne","grounded","rail"} do
            table.insert(definition.rules,{
                action=action,context=context,exclude_balanced=context=="grounded",direction=direction,priority=0,window_ms=300,
                repeat_limit=if direction==0 or direction==4 or direction==6 then 3 else 1,
                repeat_ms=if direction==0 or direction==4 or direction==6 then 300 else 0,
                cancel_controls=if direction==0 or direction==4 or direction==6 then 0x3b030 else 0,
                after_release=context~="airborne",
                steps={{source="button",code=14,edge="press"}},
            })
        end
    end
    for _,context in {"grounded","airborne"} do
        for _,nose in {false,true} do
            table.insert(definition.rules,{
                action=if nose then "balance_front" else "balance_rear",
                context=context,priority=5,window_ms=450,opposed_axis=true,inclusive_boundary=true,
                steps={{source="direction",code=if nose then 2 else 8,edge="press"},
                    {source="direction",code=if nose then 8 else 2,edge="press"}},
            })
        end
    end
    -- These are the existing supported single-press profiles. Up-right's
    -- unsupported Madonna binding stays unavailable; it never becomes another grab.
    for _,direction in {0,1,2,3,4,6,7,8} do
        local profile=Selection.named("grab",directions[direction],1)
        assert(profile,"missing existing grab binding")
        for _,context in {"airborne","grounded","rail"} do
            table.insert(definition.rules,{
                action="grab",grab=profile,cancel_controls=0x39030,
                context=context,exclude_balanced=context=="grounded",direction=direction,priority=3,window_ms=300,
                after_release=context~="airborne",
                steps={{source="button",code=13,edge="press"}},
            })
        end
    end
    -- Native pressure/alignment methods; these do not claim a named grind.
    for _,direction in {0,8,2} do
        for _,context in {"airborne","rail","grounded"} do
            table.insert(definition.rules,{
                action=if direction==8 then "rail_nose" elseif direction==2 then "rail_tail" else "rail_align",
                context=context,exclude_balanced=context=="grounded",direction=direction,priority=4,window_ms=300,
                after_release=context=="grounded",cancel_controls=0x37030,
                steps={{source="button",code=15,edge="press"}},
            })
        end
    end
    return definition
end

function Program.new(input,board,camera,animation,skater)
    assert(type(input) == "table" and type(input.program) == "function"
        and type(input.program_status) == "function" and type(input.program_press) == "function" and type(input.program_decide) == "function" and type(input.program_hold) == "function" and type(input.program_steps) == "function" and type(input.program_end_balance) == "function" and type(input.program_turn) == "function", "native input programs are unavailable")
    assert(type(board)=="table" and type(board.motion)=="function","native board observation is unavailable")
    assert(type(animation)=="table","native animation services are unavailable")
    return setmetatable({input=input,board=board,active=false,launch_input=nil,push_input=nil,
        animation=animation,skater=skater,camera_input=if camera then CameraInput.new(input,camera) else nil},Program)
end

function Program:start(controller)
    if self.cleanup_pending then return false, "previous native ownership has not been released" end
    if self.active then return false, "the input program is already active" end
    local definition=Program.definition(controller)
    local acquired=false
    local called,ok,why=pcall(function()
        local accepted,reason=self.input.program(definition)
        if accepted~=true then return false,reason end
        acquired=true;self.active=true;self.failure=nil
        local status=self:status()
        if not status then return false,"native input ownership was lost" end
        self.vert_input=VertInput.new(self.input.program_press,self.input.program_turn,status.activation_cursor,
            self.input.program_clearance,status.physics_cursor,self.input.program_air_motion)
        self.wallplant=nil
        self.wallplant_pose=WallplantPose.new(self.animation,self.skater and self.skater.frame)
        self.wallplant_pose:prepare()
        self.wallplant=WallplantInput.new(self.input.program_press,self.input.program_contact_motion,
            status.activation_cursor,status.physics_cursor,self.wallplant_pose,self.diagnostic)
        self.physics_input=PhysicsInput.new(self.input.program_steps,status.physics_cursor)
        self.balance_input=BalanceInput.new(self.input.program_hold,self.input.program_end_balance)
        self.grind_balance=GrindBalance.new();self.grind_balance:stop()
        self.casper=CasperRuntime.new(self.input,self.animation,status.activation_cursor)
        self.balance_turn_input=BalanceTurnInput.new(self.input.program_press,self.input.program_turn,status.activation_cursor)
        self.push_input=PushInput.new(self.input.program_press,self.input.program_hold,self.board.motion)
        self.launch_input=LaunchInput.new(self.input.program_press,self.input.program_decide,status.activation_cursor)
        return true
    end)
    if not called then
        self.failure=tostring(ok)
        self:stop()
        return false,self.failure
    end
    if not ok then
        if acquired and self.active then self:stop() end
        return false,why
    end
    self.failure=nil
    return true
end

-- Preserve the first refusal before releasing ownership. Most policy failures
-- return a reason instead of throwing; the host error guard cannot report them.
function Program:fail(why)
    self.failure=self.failure or why or "Native controls are no longer available."
    self:stop()
end

function Program:status()
    if not self.active then return nil end
    local receipt, why = self.input.program_status()
    if receipt == nil or not receipt.enabled then
        -- Focus, map or owner changes require explicit reacquisition. Never
        -- synthesize a fresh edge by reinstalling a held controller every frame.
        -- Release owner-scoped query/camera state even if the input service
        -- already revoked its program. Keep failed cleanup visible and block
        -- reacquisition; discarding Lua handles alone does not release leases.
        self:fail(why or "native input ownership was lost")
        return nil
    end
    self.last_owner=receipt.owner_episode or (receipt.frame and receipt.frame.owner_episode) or self.last_owner
    return receipt
end

function Program:setup(prefix)
    local status=self:status()
    if not status or not self.launch_input then return "unknown" end
    local selection,why=self.launch_input:poll(status,prefix)
    if selection == nil then
        self:fail(why)
        return "unknown",why
    end
    return selection
end

function Program:physics()
    if not self:status() or not self.physics_input then return nil,"native input ownership was lost" end
    local rows,why,more=self.physics_input:poll()
    if rows then
        for _,row in rows do
            self.last_owner=row.context.owner_episode
            if self.grind_balance then self.grind_balance:sample(row) end
            if self.diagnostic then self.diagnostic:record("physics",row) end
        end
    else self:fail(why) end
    return rows,why,more
end

function Program:poll()
    self.wallplant_pose:prepare()
    local rows,physics_why,more=self:physics()
    if not rows then return "unknown",physics_why end
    -- Landing gets the common original journal prefix before ground setup.
    -- If history is backlogged, defer commands until all preceding physics is read.
    if more then
        local observed,why=self.vert_input:observe(rows)
        if not observed then self:fail(why);return "unknown",why end
        local status=self:status()
        if not status then return "unknown","native input ownership was lost" end
        local ok,why=self.balance_input:poll(rows,status,function(row,view) self.casper:sample(row,view) end)
        if not ok then self:fail(why);return "unknown",why end
        local plant_ok,plant_why=self.wallplant:observe(rows)
        if not plant_ok then self:fail(plant_why);return "unknown",plant_why end
        self.push_input:stop()
        return "unknown","original physics history is still draining"
    end
    local ok,vert_why,prefix=self.vert_input:poll(rows)
    if not ok then self:fail(vert_why);return "unknown",vert_why end
    local status=self:status()
    if not status then return "unknown","native input ownership was lost" end
    if self.balance_input then
        local ok,balance_why=self.balance_input:poll(rows,status,function(row,view) self.casper:sample(row,view) end)
        if not ok then self:fail(balance_why);return "unknown",balance_why end
    end
    local plant_ok,plant_why=self.wallplant:poll(rows,status,prefix)
    if not plant_ok then self:fail(plant_why);return "unknown",plant_why end
    local view=self.balance_input and self.balance_input:snapshot(status)
    local casper_ok,casper_why=self.casper:poll(status,prefix,view)
    if not casper_ok then self:fail(casper_why);return "unknown",casper_why end
    local selection,why=self:setup(prefix)
    if not self.active then return selection,why end
    if self.balance_turn_input then
        local ok,turn_why=self.balance_turn_input:poll(status,prefix)
        if not ok then self:fail(turn_why);return "unknown",turn_why end
    end
    if self.push_input then
        local balance=status.balance
        if self.wallplant:busy() or (balance and (balance.pending or balance.holding or balance.releasing)) then self.push_input:stop()
        else self.push_input:poll() end
    end
    if self.grind_balance and self.skater and self.skater.control_state and self.skater.wipeout then
        local capture=self.input.program_press(0)
        if capture then
            local ok,reason=self.grind_balance:finish_if_needed(self.skater.control_state(),capture.observed_at,self.skater.wipeout)
            if ok~=nil and self.diagnostic then self.diagnostic:record("grind_endpoint",{accepted=ok,reason=reason}) end
        end
    end
    if self.camera_input then self.camera_input:poll(status) end
    return selection,why
end

function Program:balance()
    local status=self:status()
    local view=if self.balance_input then self.balance_input:snapshot(status) else nil
    self.draw_balance_receipt=status and status.balance
    if view and self.casper then
        local phase=self.casper.phase
        if phase.phase=="hold" and phase.credited then view.trick="Casper"
        elseif phase.phase=="flip_exit" then view.trick="Casper Flip" end
    end
    return view
end

function Program:draw(draw)
    local view=self:balance()
    local drawn,draw_reason=BalanceHud.draw(draw,view)
    if not drawn and self.grind_balance and self.skater and self.skater.control_state then
        local frame=self.skater.control_state()
        local capture=self.input.program_press(0)
        local now=capture and capture.observed_at
        if now then
            local grind=self.grind_balance:snapshot(frame,now)
            drawn,draw_reason=BalanceHud.draw(draw,grind)
            if drawn then view=grind end
        end
    end
    if self.diagnostic and (drawn~=self.last_drawn or draw_reason~=self.last_draw_reason or (view and view.active~=self.last_balance_active)) then
        self.diagnostic:record("balance_hud",{drawn=drawn,submission_only=true,reason=draw_reason,view=view,active=self.active,
            balance_sequence=self.balance_input and self.balance_input.sequence,
            balance_episode=self.balance_input and self.balance_input.episode,
            closed_sequence=self.balance_input and self.balance_input.closed,
            closed_episode=self.balance_input and self.balance_input.closed_episode,
            receipt=self.draw_balance_receipt})
    end
    self.last_drawn=drawn;self.last_draw_reason=draw_reason;self.last_balance_active=view and view.active
    return drawn
end

-- Bind once to the host's existing events. Polling stays on the client thread;
-- physics policies consume original journal rows, never callback delta time.
-- A host may report an ordinary Lua error without immediately unloading the
-- plugin. Stop on the first failed gameplay callback instead of leaving its
-- capture or camera lease alive until the host's repeated-error threshold.
function Program:bind(on)
    assert(type(on)=="function" and not self.bound,"one host event binding is required")
    assert(not self.active,"bind host cleanup before acquiring native input")
    self.bound=true
    local function guarded(callback,...)
        if not self.active then return end
        local ok,why=pcall(callback,self,...)
        if not ok then
            self.failure=tostring(why)
            self:stop()
        end
    end
    on("tick",function() guarded(self.poll) end)
    on("draw",function(draw) guarded(self.draw,draw) end)
    on("level_unloading",function() self:stop() end)
    on("unload",function() self:stop() end)
end

function Program:stop()
    -- Do not let a failed camera release prevent input restoration. Both
    -- releases are idempotent and host-scoped. An unresolved release blocks
    -- reacquisition; an explicit stop/unload may retry it, never a tick.
    self.active=false
    if self.grind_balance then self.grind_balance:stop() end
    self.launch_input=nil;self.push_input=nil;self.physics_input=nil;self.balance_input=nil;self.balance_turn_input=nil;self.vert_input=nil
    local camera_ok,camera_why=true,nil
    if self.camera_input then camera_ok,camera_why=pcall(self.camera_input.stop,self.camera_input) end
    local casper_ok,casper_why=true,nil
    if self.casper then casper_ok,casper_why=pcall(self.casper.stop,self.casper) end
    local plant_ok,plant_why=true,nil
    if self.wallplant then plant_ok,plant_why=pcall(self.wallplant.stop,self.wallplant)
    elseif self.wallplant_pose then plant_ok,plant_why=pcall(self.wallplant_pose.stop,self.wallplant_pose) end
    local called,ok,why=pcall(self.input.program,nil)
    self.cleanup_pending=not camera_ok or not casper_ok or not plant_ok or not called or ok~=true
    if self.cleanup_pending then
        local problem=if not camera_ok then tostring(camera_why)
            elseif not casper_ok then tostring(casper_why)
            elseif not plant_ok then tostring(plant_why)
            elseif not called then tostring(ok) else (why or "native input release refused")
        self.failure=self.failure or problem
        return false,problem
    end
    return true
end

return Program
