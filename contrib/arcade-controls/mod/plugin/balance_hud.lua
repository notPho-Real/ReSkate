-- Gameplay presentation belongs to the plugin. Reuse the established Manual
-- layout and endpoint directions through the existing overlay API.
local Hud = {}
local function finite(value)
    return type(value)=="number" and value==value and math.abs(value)<math.huge
end
function Hud.draw(d,view)
    if not view then return false,"no_balance_view" end
    if not view.valid then return false,"invalid_balance_view" end
    if not view.active then return false,"inactive_balance_view" end
    if not finite(view.position) or not finite(view.velocity) or not finite(view.limit)
        or view.limit<=0 or view.limit>1 then return false,"invalid_balance_values" end
    local screen=d:size()
    local width,height=screen.x,screen.y
    if not finite(width) or not finite(height) or width<=0 or height<=0 then return false,"invalid_viewport" end
    local scale=math.min(width/1280,height/800)
    local style_scale=scale*1080/height -- Overlay style sizes use the upstream 1080p scale.
    if view.trick=="Grind" then
        local x,y,half=width*.5,height*.8,width*.15
        local point=function(v) return vector.create(x+math.clamp(v,-1,1)*half,y,0) end
        local danger=math.abs(view.position)
        local color=if danger>=.8 then 0xff4141ff elseif danger>=.6 then 0xffbe41ff else 0x5ae1e6ff
        d:rect(vector.create(x-half-25*scale,y-48*scale,0),vector.create(x+half+25*scale,y+36*scale,0),
            {fill=true,colour=0x080c12dc,rounding=10*style_scale})
        d:text(vector.create(x,y-38*scale,0),"GRIND",{align="centre",size=20*style_scale,colour=color})
        d:line(point(-1),point(1),{colour=0x829ba5ff,thickness=18*style_scale})
        for _,side in {-1,1} do
            d:line(point(side*.6),point(side*.8),{colour=0xffb92dff,thickness=18*style_scale})
            d:line(point(side*.8),point(side),{colour=0xeb3c37ff,thickness=18*style_scale})
            local end_point=point(side)
            d:text(vector.create(end_point.x,y+17*scale,0),"BAIL",{align="centre",size=12*style_scale,colour=0xff8278ff})
        end
        d:line(vector.create(x,y-15*scale,0),vector.create(x,y+15*scale,0),{colour=0xffffffff,thickness=3*style_scale})
        d:circle(point(view.position),14*scale,{fill=true,colour=0xffffffff})
        d:circle(point(view.position),11*scale,{fill=true,colour=color})
        return true
    end
    local x,y,half=width*.8,height*.5,height*.15
    local point=function(offset,across)
        return vector.create(x+(across or 0),y+math.clamp(offset,-1,1)*half,0)
    end
    local cursor=-math.clamp(view.position,-1,1)
    local bail=function(offset) return if view.trick=="Grind" then true elseif view.nose then offset<0 else offset>0 end
    local danger=if math.abs(view.position)>=.8 then 2 elseif math.abs(view.position)>=.6 then 1 else 0
    local color=if cursor~=0 and not bail(cursor) then 0x5ae196ff
        elseif danger==2 then 0xff4141ff elseif danger==1 then 0xffbe41ff else 0x5ae1e6ff
    local low=vector.create(x-50*scale,y-half-42*scale,0)
    local high=vector.create(x+50*scale,y+half+24*scale,0)
    d:rect(low,high,{fill=true,colour=0x080c12dc,rounding=10*style_scale})
    d:rect(low,high,{colour=if danger==2 then color else 0x96a5b4d2,
        rounding=10*style_scale,thickness=(if danger==2 then 4 else 2)*style_scale})
    local name=if view.trick=="Grind" then "GRIND" elseif view.trick=="Casper" then "CASPER"
        elseif view.trick=="Casper Flip" then "CASPER FLIP"
        elseif view.nose then "NOSE MANUAL" else "MANUAL"
    d:text(vector.create(x,low.y+10*scale,0),name,
        {align="centre",size=(if #name>8 then 14 else 20)*style_scale,
            colour=if danger==2 then color else 0xf5f8faff})
    d:line(point(-1),point(1),{colour=0x020408ff,thickness=26*style_scale})
    d:line(point(-1),point(1),{colour=0x829ba5ff,thickness=18*style_scale})
    for _,sign in {-1,1} do
        local unsafe=bail(sign)
        d:line(point(sign*.6),point(sign*.8),{colour=if unsafe then 0xffb92dff else 0x50b48cff,thickness=18*style_scale})
        d:line(point(sign*.8),point(sign*view.limit),{colour=if unsafe then 0xeb3c37ff else 0x5ae196ff,thickness=18*style_scale})
        d:line(point(sign*view.limit,-18*scale),point(sign*view.limit,18*scale),{colour=0xfff5f0ff,thickness=4*style_scale})
        local endpoint=point(sign*view.limit)
        d:text(vector.create(endpoint.x,endpoint.y+(if sign<0 then -19 else 8)*scale,0),
            if unsafe then "BAIL" else "PUT DOWN",
            {align="centre",size=12*style_scale,colour=if unsafe then 0xff8278ff else 0x82f5b4ff})
    end
    d:line(point(0,-19*scale),point(0,19*scale),{colour=0x000000ff,thickness=7*style_scale})
    d:line(point(0,-19*scale),point(0,19*scale),{colour=0xffffffff,thickness=3*style_scale})
    d:circle(point(cursor),16*scale,{fill=true,colour=0x000000ff})
    d:circle(point(cursor),14*scale,{fill=true,colour=0xffffffff})
    d:circle(point(cursor),12*scale,{fill=true,colour=color})
    return true
end
return Hud
