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
local function same_step(a,b)
    return type(a)=="number" and type(b)=="number" and a>0 and b>0 and a<=1 and b<=1
        and math.abs(f(f(a)-f(b)))<=8*2^-23
end
-- The SDK groups identities only within this original publication. These
-- copied facts may qualify origin geometry; they cannot authorize movement.
local function contact_facts(row)
    if type(row)~="table" then return nil end
    local m,c,n=row.motion,row.contacts,row.context
    if not m or not m.known or not m.root_known or not c or not c.known or not n
        or c.state~=n.state or c.state_after~=n.state or not same_step(c.seconds,row.seconds)
        or type(c.sampled_at)~="number" or type(row.at)~="number" or c.sampled_at>row.at
        or row.at-c.sampled_at>100 or not Ramp.riding(n.state,n.contacts)
        or type(c.records)~="table" or #c.records>64 then return nil end
    local contacts,last={},nil
    for _,hit in c.records do
        if hit.identity_valid and hit.static_body and hit.categories_known
            and type(hit.bone)=="number" and hit.bone>=0 and hit.bone<4
            and hit.kind~=4 and hit.kind~=5 and hit.kind~=8 and hit.kind~=11
            and type(hit.world_group)=="number" and hit.world_group>0 and hit.world_group<=64
            and type(hit.shape_group)=="number" and hit.shape_group>0 and hit.shape_group<=64 then
            -- Native wheel support does not require optional static-world
            -- owner metadata. Qualified ramp pairs still require that owner.
            last=hit
            if hit.owner_known and type(hit.owner_group)=="number" and hit.owner_group>0 and hit.owner_group<=64 then
                table.insert(contacts,{point=hit.point,normal=hit.normal,
                    shape={world=tostring(hit.world_group),index=hit.shape_group},owner=tostring(hit.owner_group),
                    surface_revision=if identity(hit.surface_revision) then hit.surface_revision else "0"})
            end
        end
    end
    return contacts,last
end
local function qualified(contacts,motion)
    if not contacts then return nil end
    local ramp=Ramp.qualify(contacts,motion.root_position,motion.board_up)
    if not ramp then return nil end
    -- Local groups prove the pair in this publication. Only the SDK's
    -- separately authenticated revisions may compare surfaces across rows.
    ramp.contacts={}
    for _,index in {ramp.first,ramp.second} do
        local source=contacts[index]
        table.insert(ramp.contacts,{point=vec(source.point),normal=vec(source.normal),
            surface_revision=source.surface_revision})
    end
    return ramp
end
function Ramp.from_step(row)
    local contacts=contact_facts(row)
    return if contacts then qualified(contacts,row.motion) else nil
end
-- Adapt only the original history row. Missing contact publication can coexist
-- with a valid AIR/ground frame; keep that distinction for the landing handoff.
-- enabled/contested belong to the caller's gameplay policy, never geometry.
function Ramp.observation(row,enabled,contested)
    if type(row)~="table" then return nil end
    local m,n=row.motion,row.context
    if not m or not m.known or not m.root_known or not n or not n.valid
        or n.sampled_at~=row.at or type(row.seconds)~="number" or row.seconds~=row.seconds
        or row.seconds<=0 or row.seconds>1 or not finite(m.root_position) or not finite(m.velocity)
        or not finite(m.board_up) then return nil end
    local contacts,last=contact_facts(row)
    local ramp=qualified(contacts,m)
    return {native=table.clone(n),seconds=f(row.seconds),position=vec(m.root_position),velocity=vec(m.velocity),up=vec(m.board_up),
        enabled=enabled==true,contested=contested==true,supported=last~=nil,has_shape=last~=nil,
        ramp_valid=ramp~=nil,native_ramp=ramp,
        contact_point=if last then vec(last.point) else {0,0,0},
        surface_revision=if last and last.owner_known and identity(last.surface_revision) then last.surface_revision else "0",
        contact_normal=if last then vec(last.normal) else {0,0,0}}
end
-- Original publisher and independently revalidated live body can disagree.
-- Keep both; callers must use the publication-specific policy, never feed
-- this body as an ordinary correlated observation or relabel the input origin.
function Ramp.publication(row,enabled,contested)
    if type(row)~="table" then return nil end
    local p,n=row.publication,row.context
    if not p or not p.known or not n or not n.valid or n.sampled_at~=row.at
        or type(p.at)~="number" or p.at<row.at or p.at-row.at>150
        or type(row.seconds)~="number" or row.seconds~=row.seconds or row.seconds<=0 or row.seconds>1
        or type(p.mismatches)~="number" or p.mismatches%1~=0 or p.mismatches<0 or p.mismatches>511 then return nil end
    local m=p.motion
    if not m or not m.known or not m.root_known or not finite(m.root_position)
        or not finite(m.velocity) or not finite(m.board_up) then return nil end
    local body={at=p.at,seconds=row.seconds,motion=m,contacts=p.support,
        context={state=p.state,contacts=p.contacts}}
    local contacts,last=contact_facts(body)
    local ramp=qualified(contacts,m)
    return {at=p.at,mismatches=p.mismatches,
        live={state=p.state,mode=p.mode,contacts=p.contacts,request_flags=p.request_flags},
        observation={native=table.clone(n),seconds=f(row.seconds),position=vec(m.root_position),
            velocity=vec(m.velocity),up=vec(m.board_up),enabled=enabled==true,contested=contested==true,
            supported=last~=nil,has_shape=last~=nil,ramp_valid=ramp~=nil,native_ramp=ramp,
            contact_point=if last then vec(last.point) else {0,0,0},
            surface_revision=if last and last.owner_known and identity(last.surface_revision) then last.surface_revision else "0",
            contact_normal=if last then vec(last.normal) else {0,0,0}}}
end
return Ramp
