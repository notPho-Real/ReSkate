local checks = 0
local function check(value, why)
    checks += 1
    assert(value, why)
end
local page
local menu_allowed = true
local function load_plugin(provided)
    local api = provided or {menu = {}}
    function api.menu.page(title, callback)
        assert(menu_allowed, "menu permission denied")
        assert(title == "Arcade Controls" and type(callback) == "function")
        assert(page == nil, "one page per plugin")
        page = callback
    end
    api.time=api.time or {now=function() return 1000 end}
    api.json=api.json or {encode=function() return "{}" end}
    api.files=api.files or {write=function()return false,"fixture"end}
    local reskate = table.freeze(api)
    local function require(name)
        if name=="catalog" then return catalog end
        assert(modules[name],name)
        return modules[name]
    end
    -- MAIN
end
local frame, widgets, ids, displayed, names, list_called
local function text(value, maximum)
    check(type(value) == "string" and #value <= maximum, "upstream widget text bound")
end
local function widget(id)
    widgets += 1
    check(widgets <= 128, "bounded page")
    if id then
        check(not ids[id] and #id <= 32, "unique bounded widget IDs")
        ids[id] = true
    end
end
local ui = {}
function ui:button(id,label)
    widget(id);text(label,60)
    return frame.button==id
end
function ui:tabs(id, choices, value)
    widget(id);check(#choices <= 32, "bounded tabs")
    return frame.tab or value
end
function ui:dropdown(id, label, choices, value)
    widget(id);text(label,60);check(#choices >= 1 and #choices <= 32,"bounded category list")
    return frame.category or value
end
function ui:text(id,label,value,placeholder)
    widget(id);text(label,60);text(placeholder,200)
    return frame.search or value
end
function ui:list(id,label,items,chosen,rows)
    widget(id);text(label,60);list_called = true;names = items
    check(#items >= 1 and #items <= 200,"nonempty bounded trick list")
    check(rows >= 3 and rows <= 12,"bounded visible rows")
    for _, item in items do text(item,80) end
    return frame.pick or chosen
end
function ui:card(title,subtitle) widget();text(title,60);text(subtitle,120);displayed=title end
function ui:info(label,value) widget();text(label,60);text(value,200) end
function ui:note(value) widget();text(value,300) end
function ui:label(value) widget();text(value,300) end
function ui:heading(value) widget();text(value,300) end
local function render(values)
    frame,widgets,ids,displayed,names,list_called = values,0,{},nil,{},false
    page(ui)
end
load_plugin()
check(type(page) == "function","page registered")
render({})
check(not displayed and #names == #catalog,"initial page shows catalog without inventing selection")
for i,trick in catalog do
    render({pick=i})
    check(displayed == trick.name,"every existing catalog entry renders its own recipe")
end
render({search="kIcKfLiP",pick=0})
check(#names > 0 and not displayed,"case insensitive search clears invisible selection")
for _, name in names do check(string.find(string.lower(name),"kickflip",1,true) ~= nil,"filter contains only matches") end
render({search="%",pick=1})
check(not list_called and not displayed,"search is literal and empty results never call list with zero items")
render({search="",category=3,pick=1})
check(displayed ~= nil,"category result selects an entry")
for _, name in names do
    local found=false
    for _, entry in catalog do if entry.name==name and entry.category=="Grab Tricks" then found=true end end
    check(found,"category never leaks another group")
end
render({category=7,pick=1})
check(not list_called and not displayed,"currently empty wall category is explicit")
render({category=1,pick=999})
check(not displayed,"stale out-of-range selection cannot index another entry")
render({tab=2})
check(displayed=="Fixed controller layout","fixed control guide renders")
-- An older/missing gameplay API leaves the guide available without claiming
-- controls. Menu permission refusal still prevents page registration.
page=nil;menu_allowed=false
check(not pcall(load_plugin) and page==nil,"denied menu cannot register")
menu_allowed=true;load_plugin();render({})
check(not displayed,"new plugin instance does not inherit prior selection")
print(tostring(checks).." Luau presentation checks passed")


-- Actual entry point and native_program module: menu enable must wait until
-- gameplay owns input, baseline once, and release on OFF/map/unload.
local function fixture()
    local f={events={},configures=0,releases=0,allowed=false,enabled=false,preparation="ready",prepares=0,logs={},enabled_logs=0}
    local api={menu={},skater={frame=function() return nil end},board={motion=function() return nil end},
        animation={game_clips=function() return nil,"loading" end,info=function() error("not loaded") end,
    mirror=function() error("not loaded") end,begin_contact=function() error("no physical contact") end,
    end_contact=function() error("no contact clip") end,
    prepare_controlled=function() return false end,
            snapshot=function() error("no supported pose") end,forget=function() error("no owned clip") end,
            begin_controlled=function() error("no phase") end,step_controlled=function() error("no phase") end,
            controlled_frame=function() error("no phase") end,end_controlled=function() error("no phase") end,
            join=function() error("no phase") end}}
    api.log=function(message,level)
        check(level=="info" or level=="warn","upstream log(message, level) contract")
        if level=="info" then
            check(message=="Controls enabled.","activation reports ownership, not native trick execution")
            f.enabled_logs+=1
        else table.insert(f.logs,message) end
    end
    api.on=function(event,callback)
        f.events[event]=f.events[event] or {}
        table.insert(f.events[event],callback)
    end
    f.emit=function(event)
        for _,callback in f.events[event] or {} do callback() end
    end
    api.input={
        allowed=function() return f.allowed end,
        program_prepare=function() f.prepares+=1;return f.preparation end,
        program=function(definition)
            if definition then
                check(definition.controller==0 and definition.observe_motion and definition.observe_contacts,
                    "entry uses the actual fixed primary-controller program")
                f.configures+=1;f.enabled=true
            else f.releases+=1;f.enabled=false end
            return true
        end,
        program_status=function()
            if not f.enabled then return nil,f.reason end
            return {enabled=true,owner_episode="4",session="1",activation_cursor="0",
                physics_cursor={session="1",epoch="1",after="0"}}
        end,
        program_steps=function()
            return {status="ready",lost="0",rows={},cursor={session="1",epoch="1",after="0"}}
        end,
        program_press=function() return {capture={known=false}} end,
        program_decide=function() error("no physical command") end,
        program_hold=function() return true end,
        program_end_balance=function() error("no physical balance") end,
        program_turn=function() error("no landing input") end,
        program_contact_motion=function(request) assert(request==nil);return {status="none",phase="none"} end,
        program_resistance=function(request) assert(request==nil);return true end,
        program_clearance=function(request)
            check(request==nil,"empty input cannot request geometry")
            return {status="cancelled"}
        end,
        program_air_motion=function() error("empty input cannot submit motion") end,
    }
    f.now=1000
    f.pad={buttons={},left_x=0,left_y=0,right_x=0,right_y=0,left_trigger=0,right_trigger=0}
    api.time={now=function() return f.now end}
    api.input.gamepad=function() return f.pad end
    api.skater.control_state=function()
        return {owner_episode="4",sampled_at=f.now,step=tostring(f.now),state=f.state or 100,
            airborne=false,wheel_contacts=0xc000}
    end
    page=nil;load_plugin(api)
    return f
end
local f=fixture()
f.emit("tick");check(f.configures==0 and f.releases==0,"loading the package leaves stock controls untouched")
render({button="gameplay"});f.emit("tick")
check(f.configures==0,"menu focus cannot acquire gameplay input")
f.allowed=true;f.emit("tick")
check(f.configures==1 and f.enabled and f.enabled_logs==1,"closing the menu enables and reports the actual Luau program once")
f.emit("tick");check(f.configures==1,"ticks cannot reinstall or replay the controller baseline")
render({button="gameplay"})
check(not f.enabled and f.releases==1,"OFF releases original control ownership")
f.emit("tick");check(f.configures==1,"OFF cannot reactivate itself")
render({button="gameplay"});f.emit("level_unloading");f.emit("tick")
check(f.configures==1,"map changes cancel pending activation")
render({button="gameplay"});f.emit("tick")
check(f.enabled and f.configures==2,"new explicit enable can acquire a fresh session")
f.enabled=false;f.emit("tick")
check(f.releases>=3,"lost native ownership runs the actual cleanup path")
check(#f.logs==1 and f.logs[1]=="Controls stopped: native input ownership was lost",
    "the first native refusal is logged before reopening the page")
f.emit("tick");check(f.configures==2,"owner loss never automatically reacquires held input")
check(#f.logs==1,"a stopped program cannot repeat its warning every frame")
render({button="gameplay"});f.emit("unload");f.emit("tick")
check(f.configures==2,"unload cancels pending enable and leaves stock controls")
-- AC05: the first configuration used to race asynchronous native asset loading.
-- Waiting does not acquire a controller, consume an edge or retry configuration.
for _,hz in {30,60,120} do
    f=fixture();f.preparation="loading";f.allowed=true
    render({button="gameplay"})
    for _=1,hz do f.emit("tick") end
    check(f.configures==0 and f.releases==0,"asset preparation leaves native input untouched")
    f.preparation="ready";f.allowed=false;f.emit("tick")
    check(f.configures==0,"ready assets do not bypass menu/focus ownership")
    f.allowed=true;f.emit("tick")
    check(f.configures==1 and f.enabled,"completed preparation activates once without a fixed delay")
    for _=1,hz do f.emit("tick") end
    check(f.configures==1,"completed preparation cannot reinstall a held controller")
end
for _,cancel in {"disable","level_unloading","unload"} do
    f=fixture();f.preparation="loading";f.allowed=true
    render({button="gameplay"});f.emit("tick")
    if cancel=="disable" then render({button="gameplay"}) else f.emit(cancel) end
    f.preparation="ready";f.emit("tick")
    check(f.configures==0,"cancelling preparation cannot enable after assets finish")
end
f=fixture();f.preparation="loading";f.allowed=true
render({button="gameplay"});f.emit("tick")
f.preparation="unavailable";f.emit("tick")
local attempts=f.prepares
f.preparation="ready";f.emit("tick")
check(f.configures==0 and f.prepares==attempts,"failed preparation requires a fresh explicit enable")
render({button="gameplay"});f.emit("tick")
check(f.configures==1,"explicit enable may use subsequently available native assets")
print(tostring(checks).." actual package presentation/lifecycle checks passed")

-- Incident 3: a wipeout recovered, then controller permission disappeared
-- about 600 ms later. The same program must resume after both interruptions.
for _,cancel in {"none","disable","level_unloading","unload","loading"} do
    local game=fixture()
    local function advance(count)
        for _=1,count do game.now+=50;game.emit("tick") end
    end
    game.allowed=true
    render({button="gameplay"});advance(2)
    game.reason="native physics reported a wipeout"
    game.enabled=false;game.state=504;advance(15)
    check(game.configures==1,"no restart during bail")
    game.state=100;advance(11)
    check(game.configures==2,"recover once on the board")
    advance(11)
    game.reason="original controller input is no longer permitted"
    game.enabled=false;game.allowed=false;advance(15)
    check(game.configures==2,"menu focus blocks restart")
    if cancel=="disable" then render({button="gameplay"})
    elseif cancel=="loading" then game.preparation="loading"
    elseif cancel~="none" then game.emit(cancel) end
    game.allowed=true;game.pad.right_trigger=1;advance(15)
    check(game.configures==2,"held RT cannot restart controls")
    game.pad.right_trigger=0;advance(10)
    check(game.configures==2,"wait for the full neutral interval")
    advance(5)
    if cancel=="loading" then
        game.preparation="ready";game.pad.buttons.a=true;advance(15)
        check(game.configures==2,"preparation cannot carry held input into a restart")
        game.pad.buttons.a=false;advance(15)
    end
    check(game.configures==(if cancel=="none" or cancel=="loading" then 3 else 2),
        "recover once from post-bail permission loss unless cancelled")
end
print("PASS: post-bail focus loss, held RT, Disable and unload")
