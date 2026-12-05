-- Travel-relative search retained from arcade_vert_runtime.cpp::geometry.
-- Callbacks are owned query operations, never world.probe point estimates.
-- A miss may retain only its cursor. A selected plan never renews its source.
local Transfer=require("vert_transfer")
local Flight=require("vert_flight")
local Search={}
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function add(a,b) return {f(a[1]+b[1]),f(a[2]+b[2]),f(a[3]+b[3])} end
local function sub(a,b) return {f(a[1]-b[1]),f(a[2]-b[2]),f(a[3]-b[3])} end
local function scale(a,x) return {f(a[1]*x),f(a[2]*x),f(a[3]*x)} end
local function dot(a,b) return f(f(f(a[1]*b[1])+f(a[2]*b[2]))+f(a[3]*b[3])) end
local function cross(a,b)
    return {f(f(a[2]*b[3])-f(a[3]*b[2])),f(f(a[3]*b[1])-f(a[1]*b[3])),f(f(a[1]*b[2])-f(a[2]*b[1]))}
end
local function unit(v)
    local n=f(math.sqrt(dot(v,v)))
    if n~=n or n<f(.00001) then return nil end
    return {f(v[1]/n),f(v[2]/n),f(v[3]/n)}
end
local offsets={{0,0},{f(-.025),0},{f(.025),0},{0,f(-.025)},{0,f(.025)}}
function Search.center(from,direction,index)
    local angles={0,f(-.4),f(.4),f(-.8),f(.8)}
    local reaches={f(.12),f(.25),f(.45),f(.7),1}
    local angle=angles[index%5+1]
    local heading=add(scale(direction,f(math.cos(angle))),scale(cross(direction,{0,1,0}),f(math.sin(angle))))
    local point=add(from.position,scale(heading,math.max(f(.8),f(f(math.sqrt(dot(from.velocity,from.velocity)))*reaches[math.floor(index/5)+1]))))
    point[2]=f(point[2]+f(.5));return point
end
function Search.floor(samples)
    if type(samples)~="table" or #samples~=5 then return nil end
    for _,sample in samples do if not sample.valid then return nil end end
    local normal=unit(cross(sub(samples[5].point,samples[4].point),sub(samples[3].point,samples[2].point)))
    if not normal or normal[2]<=0 then return nil end
    local ring={2,5,3,4,2}
    for i=1,4 do
        local face=unit(cross(sub(samples[ring[i]].point,samples[1].point),sub(samples[ring[i+1]].point,samples[1].point)))
        if not face or dot(face,normal)<f(.995) or math.abs(dot(sub(samples[i+1].point,samples[1].point),normal))>f(.005) then return nil end
    end
    for _,sample in samples do
        if sample.group~=samples[1].group and dot(sample.normal,normal)<f(.995) then return nil end
    end
    return {valid=true,point=samples[1].point,normal=normal,samples=samples}
end
function Search.crest_rays(from,origin,landing)
    local rays={}
    for k=1,3 do
        local point=add(origin,scale(sub(landing,origin),f(k*.25)))
        point[2]=f(math.max(from[2],landing[2])+3)
        for _,ray in Search.floor_rays(point) do table.insert(rays,ray) end
    end
    return rays
end
function Search.floor_rays(center)
    local rays={}
    for _,offset in offsets do
        local x,z=f(center[1]+offset[1]),f(center[3]+offset[2])
        table.insert(rays,{from={x,center[2],z},to={x,f(center[2]-12),z}})
    end
    return rays
end
-- Original nine-ray footprint aligned with the independently measured normal.
function Search.patch_rays(point,normal,reach)
    normal=unit(normal)
    if not normal or normal[2]<f(-.01) or reach<=0 or reach>12 then return nil end
    local right=unit(cross(normal,{0,1,0})) or {1,0,0}
    local forward=cross(right,normal)
    local rays={}
    for _,offset in {{0,0},{f(-.3),0},{f(.3),0},{0,f(-.4)},{0,f(.4)},
        {f(-.3),f(-.4)},{f(.3),f(-.4)},{f(-.3),f(.4)},{f(.3),f(.4)}} do
        local center=add(point,add(scale(right,offset[1]),scale(forward,offset[2])))
        table.insert(rays,{from=add(center,scale(normal,.5)),to=add(center,scale(normal,-reach))})
    end
    return rays
end
function Search.patch(samples,normal)
    normal=unit(normal)
    if not normal or type(samples)~="table" or #samples~=9 then return nil end
    for i,sample in samples do
        if not sample.valid or dot(sample.normal,normal)<f(.85) or sample.normal[2]<f(-.01) then return nil end
        if i>1 and (math.abs(dot(sub(sample.point,samples[1].point),samples[1].normal))>f(.12)
            or dot(sample.normal,samples[1].normal)<f(.85)) then return nil end
    end
    return {valid=true,point=table.clone(samples[1].point),normal=table.clone(samples[1].normal),samples=samples}
end
function Search.run(from,origin,direction,gravity,query,cursor)
    cursor=cursor or 0
    assert(type(cursor)=="number" and cursor%1==0 and cursor>=0 and cursor<=25,"invalid discovery cursor")
    local started=query.now()
    local selected=nil
    local right=cross(direction,{0,1,0})
    local speed=f(math.sqrt(dot(from.velocity,from.velocity)))
    if gravity>0 then
        local angles={0,f(-.4),f(.4),f(-.8),f(.8)}
        local reaches={f(.12),f(.25),f(.45),f(.7),1}
        for index=cursor,24 do
            local now=query.now()
            if not selected and index>cursor and now-started>=25 then
                return nil,index,"pending"
            end
            local angle=angles[index%5+1]
            local reach=reaches[math.floor(index/5)+1]
            local heading=add(scale(direction,f(math.cos(angle))),scale(right,f(math.sin(angle))))
            local center=add(from.position,scale(heading,math.max(f(.8),f(speed*reach))))
            center[2]=f(center[2]+f(.5))
            local hit=query.floor(Search.floor_rays(center))
            if not hit or not hit.valid then continue end
            local patch=query.patch(hit.point,hit.normal,.5)
            if not patch or not patch.valid then continue end
            local crest=nil
            local crest_queried=false
            for _,seconds in {f(.5),f(.8),f(1.1),f(1.4),f(1.8)} do
                local candidate=Transfer.destination(from,origin,patch,direction,gravity,seconds)
                if not candidate or (selected and candidate.cost>=selected.cost) then continue end
                if candidate.action=="spine" or candidate.action=="hip" then
                    if not crest_queried then
                        crest_queried=true;crest={}
                        for k=1,3 do
                            local middle=add(origin.point,scale(sub(candidate.landing,origin.point),f(k*.25)))
                            middle[2]=f(math.max(from.position[2],candidate.landing[2])+3)
                            local sample=query.floor(Search.floor_rays(middle))
                            if not sample or not sample.valid or sample.normal[2]<f(.05) then break end
                            table.insert(crest,sample)
                        end
                    end
                    if not Transfer.crest(origin.point,candidate.landing,crest) then continue end
                end
                local rays=Flight.clearance_segments(from.position,candidate.velocity,gravity,seconds)
                if not rays or not query.clear(rays) then continue end
                candidate.clear=true;candidate.destination=patch
                candidate.crest=if candidate.action=="acid_drop" then {} else crest
                selected=candidate
            end
        end
        if not selected and cursor<25 and query.now()-from.native.sampled_at>=25 then
            return nil,25,"pending"
        end
    end
    if not selected then
        selected=Flight.level_out(from.velocity,direction)
        if not selected then return nil,cursor,"refused" end
        local rays=Flight.clearance_segments(from.position,selected.velocity,gravity,.2,direction)
        if not rays or not query.clear(rays) then return nil,cursor,"refused" end
        selected.clear=true
    end
    local now=query.now()
    if now<from.native.sampled_at or now-from.native.sampled_at>50 or not query.current() then
        return nil,cursor,"refused"
    end
    for _,sample in selected.crest or {} do
        if not query.revalidate(sample) then return nil,cursor,"refused" end
    end
    for _,sample in (selected.destination and selected.destination.samples) or {} do
        if not query.revalidate(sample) then return nil,cursor,"refused" end
    end
    return selected,cursor,"ready"
end
return Search
