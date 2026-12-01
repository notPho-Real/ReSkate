local cursor={session="9007199254740993",epoch="7",after="9007199254740993"}
local function make_row(sequence,step,at)
    return {sequence=sequence,at=at,seconds=1/60,context={valid=true,step=step},
        input={known=true,at=at-1,left_y=10000}}
end
local row=make_row("9007199254740994","100",1000)
local page={status="ready",lost="0",cursor={session=cursor.session,epoch="7",after=row.sequence},rows={row}}
local reads=0
local input=PhysicsInput.new(function(at)
    reads+=1
    assert(at.session==cursor.session)
    return page
end,cursor)
local rows=input:poll()
assert(#rows==1 and rows[1]==row and reads==1)
page={status="ready",lost="0",cursor=table.clone(input.cursor),rows={}}
assert(#input:poll()==0,"no new physics cannot manufacture elapsed balance time")
page={status="ready",lost="0",cursor=table.clone(input.cursor),rows={row}}
assert(input:poll()==nil,"duplicate interval is rejected")
local before=reads
assert(input:poll()==nil and reads==before,"faulted consumer never silently reacquires")
for _,status in {"reset","ahead","baseline"} do
    local test=PhysicsInput.new(function() return {status=status,lost="0"} end,cursor)
    assert(test:poll()==nil)
end
for _,fault in {"overflow","owner","epoch","clock","step","duration","cursor"} do
    local current=make_row("9007199254740994","100",1000)
    local value={status="ready",lost="0",cursor=table.clone(page.cursor),rows={current}}
    if fault=="overflow" then value.lost="1"
    elseif fault=="owner" then value.cursor.session="2"
    elseif fault=="epoch" then value.cursor.epoch="8"
    elseif fault=="clock" then current.at=999
    elseif fault=="step" then current.context.step="98"
    elseif fault=="duration" then current.seconds=0/0
    elseif fault=="cursor" then value.cursor.after="9007199254740995" end
    local test=PhysicsInput.new(function() return value end,cursor)
    test.last_at,test.last_step=1000,"99"
    assert(test:poll()==nil,fault)
end
local calls,total=0,0
local batch=PhysicsInput.new(function(at)
    calls+=1
    local page_rows={}
    local first=tonumber(at.after)
    for i=1,32 do
        table.insert(page_rows,make_row(tostring(first+i),tostring(first+i),1000+first+i))
    end
    return {status="ready",lost="0",cursor={session="1",epoch="1",after=tostring(first+32)},rows=page_rows}
end,{session="1",epoch="1",after="0"})
local all,why,more=batch:poll()
assert(#all==256 and not why and more and calls==8,"one client callback has a bounded drain budget")
print("Original physics paging and interruption checks passed")
