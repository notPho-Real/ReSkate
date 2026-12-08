local now,calls=0,0
local score={owner_epoch="1",revision="1",sampled_at=0}
local hud={line=100,multiplier=3,in_trick=true,trick="Manual",manual=true}
local api={time={now=function()return now end},input={key=function()return false end,
    allowed=function()return true end,gamepad=function()return {} end},
    skater={control_state=function()return {} end},score={
        native_sequences=function()calls+=1;return score end,current=function()return hud end}}
local d=Diagnostic.new(api)
local seen={}
function d:record(kind,value) if kind=="native_score" then table.insert(seen,value) end end
for i=0,5 do now=i*1000/120;d:tick({active=true}) end
assert(calls==6,"native score continuity must be queried on every client tick")
assert(#seen==1,"unchanged observations need not flood the recorder")
now=43;score={owner_epoch="1",revision="2",sampled_at=43};d:tick({active=true})
assert(#seen==2 and seen[2].sequences.revision=="2","revision within heartbeat must be retained")
now=44;hud={line=0,multiplier=1,in_trick=false,trick="",manual=false};d:tick({active=true})
assert(#seen==3 and seen[3].hud.line==0,"combo reset cannot wait for bulk snapshot")
now=45;score=nil;hud=nil;d:tick({active=true})
assert(#seen==4 and not seen[4].sequence_available and not seen[4].hud_available,"observation loss is explicit")
now=46;score={owner_epoch="2",revision="1",sampled_at=46};d:tick({active=true})
assert(#seen==5 and seen[5].sequences.owner_epoch=="2","reacquired owner remains distinct")
print("PASS: per-tick native score continuity, intra-heartbeat revision and combo reset capture, explicit gaps")
