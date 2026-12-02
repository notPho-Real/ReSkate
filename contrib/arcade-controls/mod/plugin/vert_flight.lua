-- Level Out velocity policy retained from the accepted native controller.
-- This returns a proposal only. Original trigger ownership, clearance and the
-- bounded native AIR writer must independently admit and commit it.
local Flight={}
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function vector(v)
    if type(v)~="table" then return nil end
    local result={}
    for i=1,3 do
        if type(v[i])~="number" then return nil end
        result[i]=f(v[i])
    end
    return result
end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function length(v) return f(math.sqrt(dot(v,v))) end
local function finite(v)
    for i=1,3 do if v[i]~=v[i] or math.abs(v[i])>100000 then return false end end
    return true
end
function Flight.level_out(velocity,direction)
    velocity,direction=vector(velocity),vector(direction)
    if not velocity or not direction then return nil end
    -- Native horizontal normalization ignores the vertical direction lane.
    direction[2]=0
    local size=length(direction)
    if size~=size or size==math.huge or size<f(.00001) then return nil end
    for i=1,3 do direction[i]=f(direction[i]/size) end
    local speed=length(velocity)
    if not finite(velocity) or speed>50 or length(direction)<f(.9) then return nil end
    local vertical_limit=f(speed*f(.35))
    local vy=math.clamp(velocity[2],-vertical_limit,vertical_limit)
    local horizontal=f(math.sqrt(math.max(0,f(f(speed*speed)-f(vy*vy)))))
    local result={f(direction[1]*horizontal),vy,f(direction[3]*horizontal)}
    local delta={}
    for i=1,3 do delta[i]=f(result[i]-velocity[i]) end
    local change=length(delta)
    local budget=math.min(8,f(speed*f(.65)))
    if change>budget then
        local ratio=f(budget/change)
        for i=1,3 do result[i]=f(velocity[i]+f(delta[i]*ratio)) end
    end
    return {action="level_out",velocity=result,direction=direction,normal={0,1,0},clear=false}
end
local function unit(v)
    local size=length(v)
    if size~=size or size==math.huge or size<f(.00001) then return nil end
    return {f(v[1]/size),f(v[2]/size),f(v[3]/size)}
end
local function cross(a,b)
    return {f(f(a[2]*b[3])-f(a[3]*b[2])),f(f(a[3]*b[1])-f(a[1]*b[3])),
        f(f(a[1]*b[2])-f(a[2]*b[1]))}
end
-- The matching orientation proposal preserves translation and the native
-- 2.5 radians/second limit. It never writes an articulated body or native target.
function Flight.align(target,normal,seconds)
    normal=vector(normal)
    if type(target)~="table" or not normal or not finite(normal)
        or type(seconds)~="number" then return nil end
    seconds=f(seconds)
    normal=unit(normal)
    if not normal or seconds~=seconds or seconds<=0 or seconds>f(.1) then return nil end
    local result={}
    for i=1,16 do
        if type(target[i])~="number" or target[i]~=target[i] or math.abs(target[i])==math.huge then return nil end
        result[i]=f(target[i])
    end
    local up=unit({result[5],result[6],result[7]})
    if not up then return nil end
    local axis=unit(cross(up,normal))
    local cosine=math.clamp(dot(up,normal),-1,1)
    if cosine>f(.99999) or not axis then return nil end
    local angle=math.min(f(math.acos(cosine)),f(2.5*seconds))
    local c,s=f(math.cos(angle)),f(math.sin(angle))
    for row=1,9,4 do
        local v={result[row],result[row+1],result[row+2]}
        local perpendicular=cross(axis,v)
        local parallel=f(dot(axis,v)*f(1-c))
        for i=1,3 do
            result[row+i-1]=f(f(f(v[i]*c)+f(perpendicular[i]*s))+f(axis[i]*parallel))
        end
    end
    return result
end
-- The retained finite swept-ray policy. This is a query proposal, never a
-- clearance receipt: the SDK must still authenticate the same owner/world,
-- account every cast, reject obstructions and revalidate all exclusions.
-- Keep the entire 72-ray transaction; partial batches cannot admit motion.
function Flight.clearance_segments(point,velocity,gravity,seconds,direction)
    point,velocity=vector(point),vector(velocity)
    if not point or not velocity or not finite(point) or not finite(velocity)
        or type(gravity)~="number" or type(seconds)~="number" then return nil end
    gravity,seconds=f(gravity),f(seconds)
    if gravity~=gravity or gravity<0 or gravity>60 or seconds~=seconds
        or seconds<=0 or seconds>f(2.5) then return nil end
    local heading=unit({velocity[1],0,velocity[3]})
    if not heading then
        direction=vector(direction)
        if not direction then return nil end
        heading=unit({direction[1],0,direction[3]})
    end
    if not heading then return nil end
    local right=unit(cross(heading,{0,1,0}))
    if not right then return nil end
    local function position(t,side,height)
        local result={}
        for i=1,3 do result[i]=f(point[i]+f(velocity[i]*t)) end
        result[2]=f(result[2]-f(f(f(f(.5)*gravity)*t)*t))
        for i=1,3 do
            local shift=f(f(right[i]*side)+(if i==2 then height else 0))
            result[i]=f(result[i]+shift)
        end
        return result
    end
    local rays={}
    for step=0,11 do
        local start_time=f(f(seconds*step)/12)
        local end_time=f(f(seconds*(step+1))/12)
        for _,height in {f(.15),f(1.6)} do
            for _,side in {0,f(-.3),f(.3)} do
                local from,to=position(start_time,side,height),position(end_time,side,height)
                local delta={f(to[1]-from[1]),f(to[2]-from[2]),f(to[3]-from[3])}
                if dot(delta,delta)<=f(1e-12) then return nil end
                table.insert(rays,{from=from,to=to})
            end
        end
    end
    return rays
end
return Flight
