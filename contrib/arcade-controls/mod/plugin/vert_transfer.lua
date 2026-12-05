-- Retained destination solver from arcade_vert_air.h::vert_destination.
-- This is policy only: copied geometry is not an owned query receipt. The live
-- adapter must authenticate destination/crest owners and complete clearance
-- before submitting through the existing SDK motion owner.
local Transfer={}
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function scale(a,b) return {f(a[1]*b),f(a[2]*b),f(a[3]*b)} end
local function length(a) return f(math.sqrt(dot(a,a))) end
local function vector(a)
    if type(a)~="table" then return nil end
    local out={}
    for i=1,3 do
        local x=a[i]
        if type(x)~="number" or x~=x or math.abs(x)>100000 then return nil end
        out[i]=f(x)
    end
    return out
end
local function horizontal(a)
    local out={a[1],0,a[3]}
    local size=length(out)
    if size<f(.00001) then return {0,0,0} end
    return {f(out[1]/size),0,f(out[3]/size)}
end
function Transfer.destination(from,origin,patch,direction,gravity,seconds)
    if not origin.valid or not patch.valid then return nil end
    local position,velocity=vector(from.position),vector(from.velocity)
    local target,normal=vector(patch.point),vector(patch.normal)
    local origin_point,origin_normal=vector(origin.point),vector(origin.normal)
    direction=vector(direction)
    if not position or not velocity or not target or not normal or not origin_point or not origin_normal
        or not direction or type(gravity)~="number" or type(seconds)~="number" then return nil end
    gravity,seconds=f(gravity),f(seconds)
    if gravity~=gravity or gravity<3 or gravity>60 or seconds~=seconds or seconds<f(.25) or seconds>f(2.5)
        or math.abs(f(dot(normal,normal)-1))>f(.02) or normal[2]<f(.15) or normal[2]>f(.92) then return nil end
    direction=horizontal(direction)
    if length(direction)<f(.9) then return nil end
    local displacement=sub(target,position)
    local across=horizontal(displacement)
    if dot(across,direction)<f(.35) or f(math.sqrt(displacement[1]^2+displacement[3]^2))<f(.75) then return nil end
    local requested=scale(displacement,f(1/seconds))
    requested[2]=f(requested[2]+f(f(f(.5)*gravity)*seconds))
    local arrival=table.clone(requested)
    arrival[2]=f(arrival[2]-f(gravity*seconds))
    local speed=length(velocity)
    local change=length(sub(requested,velocity))
    local impact=f(-dot(arrival,normal))
    local along=length(sub(arrival,scale(normal,dot(arrival,normal))))
    if length(requested)>f(speed*f(1.05)) or change>math.min(8,f(speed*f(.65)))
        or arrival[2]>=f(-.5) or impact<f(.1) or impact>math.min(6,f(along*f(.65))) or along<2 then return nil end
    local downhill=horizontal(normal)
    if dot(horizontal(arrival),downhill)<f(.5) then return nil end
    local alignment=dot(horizontal(origin_normal),downhill)
    local drop=f(origin_point[2]-target[2])
    local action
    if velocity[2]<f(-.5) and drop>f(.75) then action="acid_drop"
    elseif alignment<f(-.7) then action="spine"
    elseif alignment<f(.7) then action="hip"
    elseif drop>f(.75) then action="acid_drop"
    else return nil end
    return {action=action,velocity=requested,landing=target,normal=normal,
        direction=horizontal(arrival),seconds=seconds,
        cost=f(f(change+f(4*f(1-dot(across,direction))))+f(f(.1)*seconds)),
        clear=false}
end
-- Three independently owned support queries are required for Spine/Hip. Their
-- actual owner validation belongs to the existing query service, not this test.
function Transfer.crest(origin,landing,samples)
    if type(samples)~="table" or #samples~=3 then return false end
    local highest=-100000
    for _,sample in samples do
        local point,normal=vector(sample.point),vector(sample.normal)
        if not sample.valid or not point or not normal or normal[2]<f(.05) then return false end
        highest=math.max(highest,point[2])
    end
    return highest>=f(math.max(origin[2],landing[2])-f(.25))
end
return Transfer
