local now,header,saved=0,nil,nil
local api={time={now=function()return now end},json={encode=function(value)
    if value.kind then
        return if value.kind=="physics" then '"'..string.rep("p",220000)..'"' else '"'..value.kind..'"'
    end
    header=value;return "{}"
end},files={write=function(_,raw)saved=raw;return true end},log=function()end}
local recorder=Diagnostic.new(api)
recorder:record("wallplant_refusal",{reason="native_state"})
recorder:record("native_score",{multiplier=4})
for i=1,25 do now+=10;recorder:record("physics",{state=100}) end
recorder:record("balance_hud",{drawn=false})
assert(recorder:save("pressure"))
assert(string.find(saved,'"wallplant_refusal"',1,true),"early refusal evicted by dense physical snapshots")
assert(string.find(saved,'"native_score"',1,true),"score transition evicted")
assert(string.find(saved,'"balance_hud"',1,true),"HUD transition evicted")
assert(#saved<=4*1024*1024)
assert(header.size_dropped>0 and header.size_dropped_by_kind.physics==header.size_dropped)
assert(header.record_count+header.size_dropped==28)
local emitted,reason=Hud.draw({},nil)
assert(not emitted and reason=="no_balance_view")
emitted,reason=Hud.draw({},{valid=false})
assert(not emitted and reason=="invalid_balance_view")
emitted,reason=Hud.draw({},{valid=true,active=false})
assert(not emitted and reason=="inactive_balance_view")
emitted,reason=Hud.draw({},{valid=true,active=true,position=0/0})
assert(not emitted and reason=="invalid_balance_values")
emitted,reason=Hud.draw({size=function()return {x=0,y=800}end},{valid=true,active=true,position=0,velocity=0,limit=1})
assert(not emitted and reason=="invalid_viewport")
print("PASS: byte-pressure failure/score/HUD retention, bounded file, disclosed sample losses, meter rejection reasons")

local buttons={}
for _,key in {"a","b","back","down","lb","left","left_stick","rb","right","right_stick","start","up","x","y"} do
    buttons[key]=key=="a" or key=="y"
end
local event={sequence="9007199254740993",at_ms=3434479384,pad={buttons=buttons,left_trigger=0,right_trigger=1,
    left_x=.125,left_y=-.25,right_x=.5,right_y=-1,playstation=false}}
local events=table.create(65,event)
local seen={}
api.json.encode=function(row)table.insert(seen,row);return "{}" end
local log=Diagnostic.new(api)
local page={events=events,cursor="next",lost=3}
log:record("original_input_history",{page=page,event_count=#events})
local packed=seen[1].value.page
assert(#packed.events==65,"input history clipped after 64 events")
assert(packed.cursor=="next" and packed.lost==3 and events[1].pad==event.pad)
for i,x in {event.sequence,event.at_ms,8193,0,1,.125,-.25,.5,-1,false} do assert(packed.events[65][i]==x) end
buttons.extra=true
log:record("original_input_history",{page=page})
assert(seen[2].value.page.events[65].pad.buttons.extra,"unrecognized inputs lost")
local turn={episode="2",transition="3434466318",status="tracking"}
local sample={balance={turn=turn,supported=true},context={state=100}}
for i=1,2 do log:record("physics",sample) end
turn.status="rejected";turn.rejection="identity"
log:record("physics",sample)
local transitions={}
for _,row in seen do if row.kind=="pivot_transition" then table.insert(transitions,row.value) end end
assert(#transitions==2 and transitions[1].balance.turn.status=="tracking" and transitions[2].balance.turn.rejection=="identity","missing pivot evidence")
log:record("trick_landed",{name="",points=9})
assert(seen[#seen].value.name_available==false)

local state=504
api.skater={control_state=function()return {state=state,sampled_at=now} end}
for _,at in {3434428849,3434481482} do
    now=at
    log:record("line_broken",{reason="wipeout"})
    assert(seen[#seen].kind=="line_broken")
    now+=67
    log:record("trick_started",{})
    assert(seen[#seen].kind=="offboard_event" and seen[#seen].value.raw_kind=="trick_started","phantom restart")
    now+=33
    log:record("line_broken",{reason="wipeout"})
    assert(seen[#seen].kind=="offboard_event" and seen[#seen].value.raw_kind=="line_broken","duplicate break")
    state=100
    log:record("trick_started",{})
    assert(seen[#seen].kind=="trick_started")
    state=504
end
print("PASS: input packing, pivot evidence, missing labels and offboard fall replay")
