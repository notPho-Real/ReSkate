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
        if selection==nil then
            local published="0"
            for _,row in rows do if row.at<=c.now then published=row.sequence end end
            return {tail=published}
        end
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

-- Trigger policy uses original sampled levels, never synthesized press edges.
for _,trigger in {1,2,3} do
    local c,rows,claims,add,poll,input=fixture()
    local function sample(phase,held,at)
        c.now=at;c.native.sampled_at=at
        return input:observe_controls(c,phase,{known=true,at=at,
            controls={available=true,triggers=held}})
    end
    local denied,view=sample("manual",trigger,1000)
    assert(not denied.enabled and not view.branch_ready and view.reserve_controls==0,
        "preheld trigger cannot start Casper")
    local free,ready=sample("manual",0,1001)
    assert(free.enabled and ready.branch_ready)
    local spinning,owned=sample("hold",trigger,1010)
    assert(spinning.enabled and owned.branch_ready and owned.reserve_controls==bit32.lshift(trigger,16))
    assert(spinning.spin_direction==(if trigger==1 then 1 elseif trigger==2 then -1 else 0))
    local exiting,retained=sample("direct_exit",trigger,1020)
    assert(exiting.enabled and exiting.spin_direction==0 and retained.releasing and not retained.branch_ready)
    local manual,release=sample("manual",trigger,1030)
    assert(manual.enabled and release.releasing and not release.branch_ready,
        "held rotation input cannot become a fresh Manual command")
    local final,cleared=sample("manual",0,1040)
    assert(final.enabled and cleared.branch_ready and cleared.reserve_controls==0)
    input_checks+=1
end
for _,change in {"episode","owner","stance","pose","gap","missing"} do
    local c,rows,claims,add,poll,input=fixture()
    local original={known=true,at=1000,controls={available=true,triggers=2}}
    input:observe_controls(c,"hold",original)
    c.now=1010;c.native.sampled_at=1010;original.at=1010
    if change=="episode" then c.manual_episode="999"
    elseif change=="owner" then c.native.owner_episode="999"
    elseif change=="stance" then c.native.request_flags=bit32.bxor(c.native.request_flags,0x20)
    elseif change=="pose" then c.manual_pose="nose_manual"
    elseif change=="gap" then c.now=1200;c.native.sampled_at=1200;original.at=1200
    else original.known=false end
    local context,view=input:observe_controls(c,"manual",original)
    assert(not context.enabled and view.reserve_controls==0 and not view.branch_ready,
        "trigger remainder cannot survive "..change)
    input_checks+=1
end
print(input_checks.." total Casper journal/trigger ownership checks passed")

-- Interleaving phase selection with level observation must not drop the
-- rotation remainder during an authored exit.
do
    local c,rows,claims,add,poll,input=fixture()
    for _,phase in {"hold","flip_exit","direct_exit","manual"} do
        c.now+=10;c.native.sampled_at=c.now
        local context,view=input:observe_controls(c,phase,{known=true,at=c.now,
            controls={available=true,triggers=2}})
        assert(view.reserve_controls==0x20000)
        assert(input:poll(context,phase)==nil)
        if phase=="manual" then
            add(14,c.now);add(15,c.now+1);c.now+=2;c.native.sampled_at=c.now
            context,view=input:observe_controls(c,phase,{known=true,at=c.now,
                controls={available=true,triggers=2}})
            assert(input:poll(context,phase)==nil and #claims==0,
                "held rotation remainder blocks a fresh branch until release")
        end
    end
end


-- Steering/balance edges may wrap the shared journal while X/Y/LT/RT remain
-- idle. Each reader advances through the common inspected prefix, not only its
-- matching button; genuine loss still fails closed in the cases above.
do
    local c=table.clone(cases.clock[1].context);c.native=table.clone(c.native)
    c.playback_available=true
    local tail,oldest=0,0
    local rows={}
    local function read(control,selection)
        if selection==nil then return {tail=tostring(tail)} end
        if type(selection)=="table" then
            if tonumber(selection.after)<oldest then return {lost=true} end
            for _,row in rows do
                if row.control==control and tonumber(row.sequence)>tonumber(selection.after) then return row end
            end
        else
            for _,row in rows do
                if row.control==control and row.sequence==selection then row.claimed=true;return row end
            end
        end
    end
    local input=Input.new(read,"0")
    for i=1,300 do
        tail+=4;oldest=math.max(0,tail-100)
        c.now=1000+i*16;c.native.sampled_at=c.now
        assert(input:claim_triggers(c,"manual",{tail=tostring(tail)},0))
        local request,why=input:poll(c,"manual",tostring(tail))
        assert(not request and not why,"idle observers cannot manufacture a history gap")
    end
    for _,control in {14,15} do
        tail+=1
        table.insert(rows,{control=control,sequence=tostring(tail),cursor=tostring(tail),at=c.now,
            origin=table.clone(c.native),current=table.clone(c.native),
            balance_episode=c.manual_episode,claimed=false})
    end
    local request=assert(input:poll(c,"manual",tostring(tail)))
    assert(request.action=="balance_branch_one","fresh entry still follows long idle history")
end
print("Casper idle readers survive unrelated journal wrap without input replay")
