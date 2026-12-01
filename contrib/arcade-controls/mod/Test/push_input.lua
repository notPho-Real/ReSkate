local calls={}
local capture={known=true,at=1,left_x=0,left_y=20000,push_permitted=true,context={valid=true}}
local motion={velocity=vector.create(0,0,2)}
local input=PushInput.new(function() return {capture=capture} end,
    function(action,active) assert(action=="push");table.insert(calls,active);return true end,
    function() return motion end)
input:poll();assert(not calls[#calls],"startup-held movement cannot start pushing")
capture.at=2;capture.left_y=0;input:poll();assert(not calls[#calls])
capture.at=3;capture.left_y=20000;input:poll();assert(calls[#calls])
for _,hz in {30,60,120} do
    for n=1,hz do
        capture.at+=1000/hz
        input:poll();assert(calls[#calls],"renewal follows original capture without a speed cap")
    end
end
motion={velocity=vector.create(0,0,100)}
input:poll();assert(calls[#calls],"native acceleration owns the speed, never a Lua target")
capture.push_permitted=false;input:poll();assert(not calls[#calls])
capture.push_permitted=true;motion=nil;input:poll();assert(not calls[#calls])
motion={velocity=vector.create(0/0,0,0)};input:poll();assert(not calls[#calls])
motion={velocity=vector.create(0,0,2)};input:poll();assert(calls[#calls])
capture.context.valid=false;input:poll();assert(not calls[#calls])
capture.context.valid=true;input:poll();assert(not calls[#calls],"lost native authority requires neutral rearming")
capture.left_y=0;input:poll();capture.left_y=20000;input:poll();assert(calls[#calls])
capture.at=0;input:poll();assert(not calls[#calls],"clock rollback cannot continue a held push")
input:stop();assert(not calls[#calls])
print("Native push policy wiring and ownership interruption checks passed")
