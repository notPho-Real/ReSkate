-- Ramp qualification migrated from the retained vert contact policy.
-- Inputs must be authenticated original wheel contacts and board-root position.
-- Identity strings are opaque SDK tokens, never native pointers. This pure
-- policy neither authenticates contacts nor grants movement/trigger ownership.
local Ramp={}
local scratch=buffer.create(4)
local function f(x)
    buffer.writef32(scratch,0,x)
    return buffer.readf32(scratch,0)
end
local function finite(v)
    if type(v)~="table" then return false end
    for i=1,3 do
        local x=v[i]
        if type(x)~="number" or x~=x or math.abs(x)>100000 then return false end
    end
    return true
end
local function vec(v) return {f(v[1]),f(v[2]),f(v[3])} end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function add(a,b) return {f(a[1]+b[1]),f(a[2]+b[2]),f(a[3]+b[3])} end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function length(v) return f(math.sqrt(dot(v,v))) end
local function identity(value)
    return type(value)=="string" and value~="0" and string.match(value,"^[1-9][0-9]*$")~=nil
end
local function contact(c,board,up)
    if type(c)~="table" or type(c.shape)~="table" or not identity(c.shape.world)
        or not identity(c.owner) or type(c.shape.index)~="number"
        or c.shape.index%1~=0 or c.shape.index<0 or c.shape.index>=4294967295
        or not finite(c.point) or not finite(c.normal) then return nil end
    local point,normal=vec(c.point),vec(c.normal)
    if math.abs(f(dot(normal,normal)-1))>=f(.02) or normal[2]<f(-.01)
        or dot(normal,up)<=f(.7) or length(sub(point,board))>=f(1.2) then return nil end
    return {point=point,normal=normal,source=c}
end
function Ramp.qualify(contacts,board,up)
    if type(contacts)~="table" or #contacts>64 or not finite(board) or not finite(up) then return nil end
    board,up=vec(board),vec(up)
    for i=1,#contacts do
        local first=contact(contacts[i],board,up)
        if first then
            for j=i+1,#contacts do
                local second=contact(contacts[j],board,up)
                if second and first.source.shape.world==second.source.shape.world then
                    local separation=length(sub(first.point,second.point))
                    if separation>=f(.15) and separation<=f(1.5)
                        and dot(first.normal,second.normal)>=f(.9) then
                        local normal=add(first.normal,second.normal)
                        local size=length(normal)
                        if size==size and size<math.huge and size>=f(.00001) then
                            local point=add(first.point,second.point)
                            for k=1,3 do point[k]=f(point[k]*.5);normal[k]=f(normal[k]/size) end
                            return {point=point,normal=normal,first=i,second=j}
                        end
                    end
                end
            end
        end
    end
    return nil
end
function Ramp.riding(state,contacts)
    return (state==100 or state==103) and (contacts==0x4000 or contacts==0x8000 or contacts==0xc000)
end
return Ramp
