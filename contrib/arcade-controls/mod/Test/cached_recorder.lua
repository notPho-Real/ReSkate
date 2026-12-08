local now,encodes,header,written=0,0,nil,nil
local api={time={now=function()return now end},json={encode=function(row)
    encodes+=1
    if row.kind then return '{"kind":"'..row.kind..'","at":'..tostring(row.at)..'}' end
    header=row;return '{}'
end},files={write=function(_,raw)written=raw;return true end},log=function()end}
local d=Diagnostic.new(api)
for i=1,2048 do now+=1;d:record("physics",{sample=i}) end
assert(encodes==2048,"each observation must be serialized on collection")
assert(d:save("marker"))
assert(encodes==2049,"save must encode only its header, never historical snapshots")
assert(header.record_count==2048 and written and #written>0)
assert(not d.ring[1].value,"do not retain duplicate decoded history")
local count,total=d.count,d.total
api.json.encode=function()error("injected encoder failure")end
assert(pcall(d.record,d,"physics",{}),"diagnostic serialization failure must not stop gameplay")
assert(d.count==count and d.total==total and d.serialization_dropped==1)
api.json.encode=function(row)if row.kind then return '{}' end;header=row;return '{}' end
now+=1600;assert(d:save("after encoder failure"))
assert(header.serialization_dropped==1)
print("PASS: 2048 observations serialize once, marker serializes one header, no duplicate decoded history, encoder failure isolated and reported")
