local width,height=1280,800
local calls={}
local draw={size=function() return vector.create(width,height,0) end}
for _,kind in {"rect","text","line","circle"} do
    draw[kind]=function(_,...) table.insert(calls,{kind,...}) end
end
local function render(view)
    calls={}
    return BalanceHud.draw(draw,view)
end
local view={valid=true,active=true,position=.3,velocity=0,limit=4000/4096,nose=false,supported=true}
assert(not render(nil) and #calls==0)
assert(render(view))
local cursor=calls[#calls]
assert(cursor[1]=="circle" and cursor[2].x==1024 and cursor[2].y==364 and cursor[3]==12)
assert(cursor[4].colour==0x5ae196ff,"positive Manual lean points up toward safe putdown")
assert(calls[3][3]=="MANUAL")
local endpoints={}
for _,call in calls do if call[1]=="text" and call[3]~="MANUAL" then table.insert(endpoints,call) end end
assert(endpoints[1][3]=="PUT DOWN" and endpoints[2][3]=="BAIL")
view.supported=false
assert(render(view) and calls[#calls][2]==cursor[2],"a retained native turn suspends dynamics without moving the meter")
view.nose=true
assert(render(view) and calls[3][3]=="NOSE MANUAL" and calls[#calls][4].colour==0x5ae1e6ff)
view.position=.9
assert(render(view) and calls[#calls][4].colour==0xff4141ff,"Nose outward lean marks the real bail side")
view.position=-.9
assert(render(view) and calls[#calls][4].colour==0x5ae196ff,"safe putdown remains visually distinct from bail")
width,height=1920,1080
assert(render(view) and math.abs(calls[#calls][2].x/width-.8)<.0001)
assert(math.abs(calls[#calls][3]-12*math.min(width/1280,height/800))<.0001)
for _,bad in {0/0,math.huge,-math.huge} do
    local invalid=table.clone(view);invalid.position=bad
    assert(not render(invalid) and #calls==0)
end
for _,field in {"active","valid"} do
    local invalid=table.clone(view);invalid[field]=false
    assert(not render(invalid) and #calls==0)
end
view.limit=0
assert(not render(view) and #calls==0)
view.limit=4000/4096;width=0
assert(not render(view) and #calls==0)
print("Manual overlay direction, endpoints, turn retention and invalid-source checks passed")
