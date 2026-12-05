local animation={game_clips=function() return nil,"loading" end,info=function() error("not loaded") end,
    mirror=function() error("not loaded") end,begin_contact=function() error("no physical contact") end,
    end_contact=function() error("no contact clip") end,
    prepare_controlled=function() return false end,
    snapshot=function() error("no supported pose") end,forget=function() error("no owned clip") end,
    begin_controlled=function() error("no phase") end,step_controlled=function() error("no phase") end,
    controlled_frame=function() error("no phase") end,end_controlled=function() error("no phase") end,
    join=function() error("no phase") end}
local calls, reads, accepted = {}, 0, true
local native_refusal
local receipt={enabled=true,activation_cursor="0",physics_cursor={session="1",epoch="1",after="0"}}
local api = {
    program = function(definition)
        table.insert(calls, {definition=definition})
        if not accepted then return false, "another native action session is active" end
        return true
    end,
    program_status = function() reads += 1; return receipt, native_refusal end,
    program_press = function() return nil end,
    program_decide = function() error("no physical command") end,
    program_hold = function() return true end,
    program_end_balance = function() error("no endpoint") end,
    program_turn = function() error("no landing input") end,
    program_contact_motion=function(request) assert(request==nil);return {status="none",phase="none"} end,
    program_resistance=function(request) assert(request==nil);return true end,
    program_steps = function() return nil end,
}
local instance = Program.new(api,{motion=function() return nil end},nil,animation,{frame=function() return nil end})
assert(instance:status() == nil and reads == 0)
accepted = false
local ok, why = instance:start(0)
assert(not ok and why == "another native action session is active" and not instance.active)
accepted = true
assert(instance:start(2))
local definition = calls[#calls].definition
assert(definition.observe_motion == true)
assert(definition.controller == 2 and definition.capture_buttons == 0xf30f and definition.capture_axes==12)
assert(definition.capture_triggers==3 and definition.rules[1].action=="select_held")
assert(#definition.air_sticks==2)
for i,binding in definition.air_sticks do
    assert(binding.control==i+7 and binding.x==(if i==1 then -31783 else 31783) and binding.y==0)
    assert(binding.prepare_control==12 and binding.preparation_ms==250 and binding.neutral_delay_ms==120)
    assert(binding.cancel_controls==(if i==1 then 0x30230 else 0x30130))
end
assert(definition.rules[1].decision_controls==0x10000 and definition.gates.trigger==31)
local expected={[0]="kickflip",[1]="varial_kickflip",[2]="pop_shove_it",
    [3]="varial_heelflip",[4]="kickflip",[6]="heelflip",[7]="hardflip",
    [8]="impossible",[9]="inward_heelflip"}
assert(definition.rules[2].action=="ollie" and definition.rules[2].context=="rail"
    and definition.rules[2].window_ms==500 and definition.rules[2].steps[1].code==12)
local at=3
for _,direction in {0,1,2,3,4,6,7,8,9} do
    for _,context in {"airborne","grounded","rail"} do
        local rule=definition.rules[at];at+=1
        assert(rule.action==expected[direction] and rule.direction==direction)
        assert(rule.context==context and rule.after_release==(context~="airborne"))
        assert(rule.exclude_balanced==(context=="grounded"))
        assert(rule.window_ms==300 and rule.steps[1].code==14)
        local repeated=direction==0 or direction==4 or direction==6
        assert(rule.repeat_limit==(if repeated then 3 else 1) and rule.repeat_ms==(if repeated then 300 else 0))
        assert(rule.cancel_controls==(if repeated then 0x3b030 else 0))
    end
end
assert(definition.axis_projection.axis=="y" and definition.axis_projection.positive==12800
    and definition.axis_projection.negative==13057 and definition.axis_projection.axis_multiplier==3
    and definition.axis_projection.cross_multiplier==2)
assert(#definition.rules==68 and definition.balance.acquisition_ms==1200)
for index,pair in {{8,9},{9,8}} do
    local rule=definition.rules[66+index]
    assert(rule.action=="board_interaction" and rule.context=="grounded" and rule.window_ms==400)
    assert(#rule.steps==2 and rule.steps[1].code==pair[1] and rule.steps[2].code==pair[2])
    for _,step in rule.steps do assert(step.source=="button" and step.edge=="press") end
end

assert(definition.balance_input.prefix==14 and definition.balance_input.control==15
    and definition.balance_input.window_ms==300 and definition.balance_input.cancel_controls==0x1330)
local rail_at=58
for _,direction in {0,8,2} do
    for _,context in {"airborne","rail","grounded"} do
        local rule=definition.rules[rail_at];rail_at+=1
        assert(rule.direction==direction and rule.context==context and rule.after_release==(context=="grounded"))
        assert(rule.action==(if direction==8 then "rail_nose" elseif direction==2 then "rail_tail" else "rail_align"))
        assert(rule.steps[1].code==15 and rule.cancel_controls==0x37030)
    end
end
assert(definition.rules[30].action=="balance_rear" and definition.rules[30].context=="grounded")
assert(definition.rules[31].action=="balance_front" and definition.rules[32].context=="airborne")
assert(definition.rules[30].opposed_axis and definition.rules[30].inclusive_boundary)
for _,rule in definition.rules do
    assert(rule.action~="balance_turn_backside" and rule.action~="balance_turn_frontside",
        "contextual balanced triggers have one Luau owner")
end
local grabs={[0]="basic_bs_grab",[1]="benihana",[2]="tailgrab",[3]="airwalk",
    [4]="melon",[6]="indy",[7]="japan",[8]="nosegrab"}
at=34
for _,direction in {0,1,2,3,4,6,7,8} do
    for _,context in {"airborne","grounded","rail"} do
        local rule=definition.rules[at];at+=1
        assert(rule.action=="grab" and rule.grab==grabs[direction] and rule.cancel_controls==0x39030)
        assert(rule.context==context and rule.direction==direction and rule.steps[1].code==13)
        assert(rule.after_release==(context~="airborne"))
    end
end
assert(definition.control_order[1] == 13 and definition.control_order[2] == 14)
local count = #calls
assert(not instance:start(2) and #calls == count)
receipt = {enabled=true, delivery="requested", requests="1", action_ticket="9007199254740993"}
assert(instance:status() == receipt and receipt.delivery == "requested")
receipt = nil
native_refusal = "original controller timestamp ordering changed"
assert(instance:status() == nil and not instance.active)
assert(instance.failure == native_refusal, "native revocation survives owned Lua cleanup")
assert(instance:status() == nil and #calls == count+1 and calls[#calls].definition==nil,
    "owner loss releases once without automatic held-input replay")
assert(instance:stop() and calls[#calls].definition == nil)
assert(instance:stop(), "disable is idempotent")
for _, controller in {-1,4,0.5,0/0,math.huge,"0"} do
    assert(not pcall(Program.definition,controller))
end
local first, second = Program.definition(0), Program.definition(0)
first.rules[1].action = "unrelated"
assert(second.rules[1].action == "select_held", "callers do not share mutable definitions")
assert(not pcall(Program.new,{}))
print("Native program binding and cancellation checks passed")

-- The real Program poll connects setup, original physics, balance and push
-- through one reader/owner. Repeated client callbacks cannot add balance time.
do
    local holds={}
    local balance={input_sequence="42",episode="1",direction=-1,
        holding=true,supported=true,pending=false,releasing=false}
    local live={enabled=true,activation_cursor="0",
        physics_cursor={session="1",epoch="1",after="0"},balance=balance}
    local row={sequence="1",at=1000,seconds=1/60,context={valid=true,step="1"},
        input={known=true,at=1000,controls={available=true,buttons=0}},balance=balance}
    local native={
        program=function() return true end,
        program_status=function() return live end,
        program_press=function() return {capture={known=false}} end,
        program_decide=function() error("no launch selected") end,
        program_hold=function(kind,active,identity)
            table.insert(holds,{kind,active,identity})
            return true
        end,
        program_end_balance=function() error("no endpoint") end,
        program_turn=function() error("no landing input") end,
        program_contact_motion=function(request) assert(request==nil);return {status="none",phase="none"} end,
        program_resistance=function(request) assert(request==nil);return true end,
        program_steps=function(cursor)
            local rows=if cursor.after=="0" then {row} else {}
            return {status="ready",lost="0",rows=rows,
                cursor={session="1",epoch="1",after="1"}}
        end,
    }
    local game=Program.new(native,{motion=function() error("balance owns locomotion") end},nil,animation,{frame=function() return nil end})
    assert(game:start(0) and game:poll()=="normal")
    assert(game:balance().supported and game:balance().active)
    assert(holds[1][1]=="balance" and holds[1][2] and holds[1][3].input_sequence=="42")
    assert(holds[2][1]=="push" and not holds[2][2])
    local draws=0
    local draw={size=function() return vector.create(1280,800,0) end}
    for _,kind in {"rect","text","line","circle"} do
        draw[kind]=function() draws+=1 end
    end
    assert(game:draw(draw) and draws>0,"the live native episode supplies the Luau meter")
    local elapsed=game:balance().elapsed
    assert(game:poll()=="normal" and game:balance().elapsed==elapsed)
    live.balance=table.clone(balance);live.balance.holding=false;live.balance.releasing=true
    assert(game:poll()=="normal" and game:balance()==nil)
    local previous_draws=draws
    assert(not game:draw(draw) and draws==previous_draws,"released balance cannot leave a lingering meter")
    assert(holds[#holds][1]=="push" and not holds[#holds][2],
        "physical putdown ownership prevents an automatic push restart")
    assert(game:stop() and game:balance()==nil and not game:draw(draw))
end
print("Composed setup, physics, balance and push poll checks passed")

-- Host callbacks must release native ownership on the first error, before the
-- host's repeated-error shutdown. These drive the real composed Program.
do
    local function fixture()
        local f={events={},configures=0,releases=0,reads=0,steps=0,camera_releases=0,clearance_held=false}
        local native={
            program=function(definition)
                if definition then f.configures+=1
                else
                    f.releases+=1
                    if f.release_throw then error("input release fault") end
                    if f.release_refused then return false,"input release refused" end
                    f.clearance_held=false
                end
                return true
            end,
            program_status=function()
                f.reads+=1
                if f.read_throw then error("observation fault") end
                if f.owner_lost then return nil end
                return {enabled=true,activation_cursor="0",
                    physics_cursor={session="1",epoch="1",after="0"}}
            end,
            program_steps=function()
                f.steps+=1
                if f.step_throw then error("physics callback fault") end
                if f.step_lost then return nil end
                if f.history_lost then return {status="reset",lost="0",rows={},
                    cursor={session="1",epoch="2",after="0"}} end
                return {status="ready",lost="0",rows={},
                    cursor={session="1",epoch="1",after="0"}}
            end,
            program_press=function()
                if f.input_lost then return nil end
                return {capture={known=false}}
            end,
            program_clearance=function(request)
                f.clearance_held=request~=nil
                return if request then {status="pending",ticket="9",completed=64,count=72}
                    else {status="cancelled"}
            end,
            program_decide=function() error("no physical command") end,
            program_hold=function() return true end,
            program_end_balance=function() error("no balance endpoint") end,
            program_turn=function() error("no landing input") end,
        program_contact_motion=function(request) assert(request==nil);return {status="none",phase="none"} end,
        program_resistance=function(request) assert(request==nil);return true end,
        }
        f.game=Program.new(native,{motion=function() return nil end},nil,animation,{frame=function() return nil end})
        f.game:bind(function(event,callback)
            assert(f.events[event]==nil,"one callback per lifecycle event")
            f.events[event]=callback
        end)
        return f
    end
    local f=fixture()
    assert(not pcall(f.game.bind,f.game,function() end),"duplicate binding refused")
    f.events.tick(1000);f.events.draw({})
    assert(f.reads==0 and f.steps==0 and f.configures==0 and f.releases==0)
    assert(f.game:start(0))
    f.events.tick(1000)
    assert(f.game.active and f.steps==1,"tick consumes original history, not supplied callback duration")
    f.events.level_unloading("old-map")
    assert(not f.game.active and f.releases==1 and not f.game.cleanup_pending)
    for _=1,120 do f.events.tick(8.333);f.events.draw({}) end
    assert(f.configures==1 and f.steps==1,"map change cannot reacquire held input")
    assert(f.game:start(0),"only explicit enable reacquires input")
    f.events.unload()
    assert(not f.game.active and f.releases==2)
    f.events.unload()
    assert(f.releases==3,"host cleanup is idempotent")

    for _,failure in {"read_throw","owner_lost"} do
        f=fixture();f[failure]=true
        local ok,why=f.game:start(0)
        assert(not ok and why and not f.game.active and f.releases==1,
            "failure after native acquisition must release before returning")
        f.events.tick(16.667)
        assert(f.configures==1 and f.steps==0)
        f[failure]=false
        assert(f.game:start(0))
        f.events.unload()
    end

    for _,source in {"tick","draw"} do
        f=fixture();assert(f.game:start(0))
        f.step_throw=source=="tick";f.read_throw=source=="draw"
        f.events[source]({})
        assert(not f.game.active and f.releases==1 and f.game.failure~=nil)
        assert(f.game.launch_input==nil and f.game.vert_input==nil and f.game.balance_input==nil)
        local reads,steps=f.reads,f.steps
        for _=1,120 do f.events.tick(16.667);f.events.draw({}) end
        assert(f.reads==reads and f.steps==steps and f.releases==1 and f.configures==1,
            "a failed callback cannot leave repeated actions or automatic release retries")
        f.read_throw=false;f.step_throw=false
        assert(f.game:start(0) and f.game.failure==nil)
        f.events.unload()
    end

    for cause,reason in {owner_lost="native input ownership was lost",
            step_lost="native physics ownership was lost",
            history_lost="original physics history was lost",
            input_lost="original input ownership was lost"} do
        f=fixture();assert(f.game:start(0));f[cause]=true
        f.events.tick(16.667)
        assert(not f.game.active and f.game.failure==reason and f.releases==1,
            "returned cancellation reasons survive native release")
        for _=1,120 do f.events.tick(16.667);f.events.draw({}) end
        assert(f.game.failure==reason and f.releases==1 and f.configures==1)
        f[cause]=false
        assert(f.game:start(0) and f.game.failure==nil,
            "a successful explicit reacquisition clears the old refusal")
        f.events.unload()
    end

    for _,failure in {"release_throw","release_refused"} do
        f=fixture();assert(f.game:start(0));f[failure]=true
        local ok,why=f.game:stop()
        assert(not ok and why and not f.game.active and f.game.cleanup_pending)
        assert(not f.game:start(0) and f.configures==1,"failed cleanup blocks reacquisition")
        f.events.tick(16.667)
        assert(f.releases==1,"no automatic cleanup retry every tick")
        f[failure]=false;f.events.unload()
        assert(not f.game.cleanup_pending and f.releases==2)
    end

    f=fixture();f.owner_lost=true;f.release_refused=true
    local started,reason=f.game:start(0)
    assert(not started and reason and not f.game.active and f.game.cleanup_pending and f.releases==1,
        "owner loss during acquisition must not immediately repeat failed cleanup")
    f.owner_lost=false
    assert(not f.game:start(0) and f.configures==1)
    f.release_refused=false;f.events.unload()
    assert(not f.game.cleanup_pending and f.releases==2)

    for _,event in {"owner_lost","level_unloading","unload","stop"} do
        f=fixture();assert(f.game:start(0))
        f.game.vert_input.query({operation="begin"})
        assert(f.clearance_held,"fixture retains a backend query across client callbacks")
        if event=="owner_lost" then f.owner_lost=true;f.events.tick(16.667)
        elseif event=="stop" then assert(f.game:stop())
        else f.events[event]() end
        assert(not f.game.active and not f.clearance_held and f.releases==1 and not f.game.cleanup_pending,
            "every ownership endpoint releases the retained query through the existing input owner")
        for _=1,120 do f.events.tick(16.667);f.events.draw({}) end
        assert(f.releases==1 and f.configures==1,"no cleanup replay or input reacquisition after owner loss")
    end
    for _,failure in {"release_throw","release_refused","camera_fault"} do
        f=fixture();assert(f.game:start(0))
        f.game.vert_input.query({operation="begin"})
        f.game.camera_input={stop=function()
            f.camera_releases+=1
            if f.camera_fault then error("camera release fault") end
        end}
        f.owner_lost=true;f[failure]=true
        f.events.tick(16.667)
        assert(not f.game.active and f.releases==1 and f.camera_releases==1 and f.game.cleanup_pending,
            "owner-loss cleanup records failures instead of losing restoration ownership")
        assert(f.clearance_held==(failure~="camera_fault"),"camera failure never skips independent query release")
        assert(not f.game:start(0) and f.configures==1,"failed owner-loss cleanup blocks reacquisition")
        f.events.tick(16.667)
        assert(f.releases==1 and f.camera_releases==1,"failed cleanup waits for explicit stop/unload")
        f[failure]=false;f.events.unload()
        assert(not f.clearance_held and not f.game.cleanup_pending and f.releases==2 and f.camera_releases==2)
    end

    f=fixture();assert(f.game:start(0))
    -- A native camera release error must not skip the independent input release.
    f.game.camera_input={stop=function()
        f.camera_releases+=1
        if f.camera_fault then error("camera release fault") end
    end}
    f.camera_fault=true
    local ok,why=f.game:stop()
    assert(not ok and string.find(why,"camera release fault",1,true))
    assert(f.releases==1 and f.camera_releases==1 and f.game.cleanup_pending and not f.game.active)
    assert(not f.game:start(0))
    f.camera_fault=false;f.events.unload()
    assert(f.releases==2 and f.camera_releases==2 and not f.game.cleanup_pending)
end
print("Gameplay host lifecycle, first-error cleanup and explicit reacquisition checks passed")
