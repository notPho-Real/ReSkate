-- Actual plugin selector against original-press API fixtures. Requests below
-- are selection evidence only, not native support or animation acceptance.
local input_checks=0
local function fixture()
    local c=table.clone(cases.clock[1].context);c.native=table.clone(c.native)
    c.now=1000;c.native.sampled_at=1000;c.playback_available=true
    local rows,claims={},{}
    local tail="0"
    local function later(a,b) return #a>#b or (#a==#b and a>b) end
    local function read(control,selection)
        if selection==nil then return {tail=tail} end
        for _,row in rows do
            if row.control==control and ((type(selection)=="table" and later(row.sequence,selection.after))
                or row.sequence==selection) then
                if row.at>c.now then continue end
                local result=table.clone(row)
                result.current=table.clone(c.native)
                if type(selection)=="string" then
                    table.insert(claims,row.sequence)
                    if row.refuse then return nil end
                    row.claimed=true;result.claimed=true
                end
                return result
            end
        end
    end
    local function add(control,at,change)
        local sequence=tostring(#rows+1)
        local row={control=control,sequence=sequence,cursor=sequence,tail=sequence,at=at,
            origin=table.clone(c.native),current=table.clone(c.native),balance_episode=c.manual_episode,
            released=true,release_sequence=tostring(100+#rows),release_at=at+1,claimed=false,lost=false}
        if change then change(row) end
        table.insert(rows,row);tail=sequence
        return row
    end
    local function poll(selector,phase,at)
        c.now=at;c.native.sampled_at=at
        return selector:poll(c,phase)
    end
    return c,rows,claims,add,poll,Input.new(read,"0")
end
for _,hz in {30,60,120} do
    for _,phase in {"manual","hold"} do
        for _,second in {14,15} do
            for _,gap in {1,17,100,199,200,201,299,300,301} do
                local c,rows,claims,add,poll,input=fixture()
                add(14,1000);add(second,1000+gap)
                local selected
                for frame=0,math.ceil((gap+50)*hz/1000) do
                    local result,why=poll(input,phase,1000+frame*1000/hz)
                    assert(not why)
                    if result then assert(not selected);selected=result end
                end
                -- The original sequence window includes callback observation;
                -- it never extends to compensate for a late client poll.
                local observed=math.ceil(gap*hz/1000)*1000/hz
                local expected=(second==15 or phase=="hold") and
                    gap<=(if second==14 then 200 else 300) and observed<=300
                assert((selected~=nil)==expected,"branch timing "..hz.."/"..phase.."/"..second.."/"..gap)
                if selected then
                    assert(#claims==2 and claims[1]=="1" and claims[2]=="2")
                    assert(selected.first_sequence=="1" and selected.sequence=="2")
                    assert(selected.variant==(if phase=="manual" then 2 elseif second==14 then 42 else 0))
                else assert(#claims==0) end
                assert(poll(input,phase,1400)==nil,"no held/repeated callback replay")
                input_checks+=1
            end
        end
    end
end
for _,change in {
    function(c,row) row.claimed=true end,
    function(c,row) row.balance_episode="999" end,
    function(c,row) row.origin.owner_episode="999" end,
    function(c,row) row.origin.contact_revision="999" end,
    function(c,row) row.origin.action_revision="999" end,
    function(c,row) row.origin.contacts=0xc000 end,
    function(c,row) row.origin.state=201;row.origin.airborne=true end,
    function(c,row) row.origin.rail_family=true end,
    function(c,row) c.manual_admitted=false end,
    function(c,row) c.playback_available=false end,
    function(c,row) c.competing_owner=true end,
    function(c,row) c.enabled=false end,
} do
    local c,rows,claims,add,poll,input=fixture()
    add(14,1000);local second=add(15,1050);change(c,second)
    assert(poll(input,"manual",1060)==nil and #claims==0,"invalid physical provenance refused")
    input_checks+=1
end
for _,boundary in {"entry","direct_exit","flip_exit"} do
    local c,rows,claims,add,poll,input=fixture()
    add(14,1000);add(15,1050)
    assert(poll(input,boundary,1060)==nil)
    assert(poll(input,"hold",1070)==nil and #claims==0,"phase boundaries retire original edges")
    input_checks+=1
end
for _,replace in {false,true} do
    local c,rows,claims,add,poll,input=fixture()
    add(14,1000);assert(poll(input,"manual",1000)==nil)
    if replace then c.manual_episode="999" else input:cancel() end
    add(15,1050)
    assert(poll(input,"manual",1060)==nil and #claims==0,"no prefix across cancellation or owner replacement")
    input_checks+=1
end
do
    local c,rows,claims,add,poll,input=fixture()
    add(14,1000);add(15,1050,function(row) row.refuse=true end)
    assert(poll(input,"manual",1060)==nil and #claims==2,"second claim refusal never starts a partial action")
    assert(poll(input,"manual",1070)==nil,"refused footprint is not replayed")
    input_checks+=1
end
do
    local c,rows,claims,add,poll,input=fixture()
    add(14,1000,function(row) row.lost=true end)
    local request,why=poll(input,"manual",1060)
    assert(not request and why=="original balance input history was lost")
    rows[1].lost=false
    assert(select(2,poll(input,"manual",1070))==why,"history loss requires explicit program restart")
    input_checks+=1
end
print(input_checks.." original-journal Casper branch checks passed; physical connection remains separate")
