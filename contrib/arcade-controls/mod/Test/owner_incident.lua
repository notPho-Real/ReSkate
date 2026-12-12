local Recovery=modules.wipeout_recovery
local Diagnostic=modules.incident_debug
local r=Recovery.new()
local pad={buttons={a=false},left_x=0,left_y=0,right_x=0,right_y=0,left_trigger=0,right_trigger=0}
local frame={owner_episode="7",state=100,airborne=false,wheel_contacts=0xc000,step="1",sampled_at=0}
local function step(now,allowed)
    frame.sampled_at=now;frame.step=tostring(now)
    return r:ready(now,allowed~=false,frame,pad)
end
r:arm("native input ownership was lost","7");assert(not r.armed)
r:arm("original controller input is no longer permitted","0");assert(not r.armed)
r:arm("original controller input is no longer permitted","7")
for t=0,1000,50 do assert(not step(t,false)) end
for t=1050,1500,50 do assert(not step(t)) end
assert(step(1550) and not r.armed)
r:arm("native physics reported a wipeout","7")
pad.buttons.a=true
for t=0,1000,50 do assert(not step(t)) end
pad.buttons.a=false
for t=1050,1500,50 do assert(not step(t)) end
assert(step(1550) and not r.armed)
r:arm("native physics reported a wipeout","7")
for t=2000,2200,50 do assert(not step(t)) end
assert(not step(2250,false))
for t=2300,2750,50 do assert(not step(t)) end
assert(step(2800))
r:arm("native physics reported a wipeout","7");assert(not step(3000))
frame.owner_episode="8";assert(not step(3500) and r.armed=="8" and not r.since)
for t=3550,4000,50 do assert(not step(t)) end
assert(step(4050),"changed observer epoch can recover after a new neutral interval")
frame.owner_episode="7"
r:arm("native physics reported a wipeout","7");assert(not step(4000));r:cancel();assert(not step(4600))
r:arm("native physics reported a wipeout","7");frame.state=504
for t=5000,6000,50 do assert(not step(t)) end
frame.state=100;assert(not step(6050));assert(not r:ready(6600,true,frame,pad))
r:cancel()
local now,writes,key,encoded=0,{},false,nil
local api={time={now=function() return now end},input={key=function(k) assert(k==119);return key end,
    allowed=function()return true end,gamepad=function()return pad end},skater={control_state=function()return frame end},
    json={encode=function(v)encoded=v;return "{}" end},
    files={write=function(path,raw)writes[path]=raw;return true end},log=function()end}
local d=Diagnostic.new(api)
local sample={context={state=201},input={buttons=4096}}
d:record("physics",sample);sample.context.state=504
assert(encoded.value.context.state==201,"serialized observation is independent of later source mutation")
assert(d:save("first"));assert(d.ring[1].encoded=="{}")
assert(not d:save("held key duplicate"))
for i=1,2200 do now+=20;d:record("wallplant_A",{sequence=tostring(i),eligible=false}) end
assert(d.count==2048 and d.total==2201)
assert(d:save("bounded"));assert(encoded.record_count==2048)
now+=46000;d:record("latest",{});assert(d:save("age bounded"));assert(encoded.record_count==1)
now+=1600;key=true;d:tick({active=false,failure="wipeout"});local saved=d.last_save
now+=2000;d:tick({active=false});assert(d.last_save==saved,"held F8 must not repeat saves")
key=false;d:tick({active=false});key=true;d:tick({active=false});assert(d.last_save==now)
for i=1,12 do now+=1600;assert(d:save("rotation")) end
local count=0;for _ in writes do count+=1 end;assert(count==8)
api.files.write=function()return false,"permission denied"end
now+=1600;local slot=d.slot;assert(not d:save("refused") and d.slot==slot)
local cycle={};cycle.self=cycle;d:record("cycle",cycle)
print("PASS: neutral-only wipeout recovery, owner/focus/Disable/stale refusals; retrospective copy, bounded ring, age, slot rotation, F8 debounce, file failure")
