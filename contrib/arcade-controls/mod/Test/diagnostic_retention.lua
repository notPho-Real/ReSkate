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
