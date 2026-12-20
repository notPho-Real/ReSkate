local Turn=modules.balance_turn_input
local checks=0
for _,direction in {0,1,2,3,4,6,7,8,9} do
    for _,scenario in {"accepted","claimed","ground","landing","expired","changed","refused","lost"} do
        local frame={valid=true,owner_episode="1",contact_revision="2",action_revision="3",
            request_flags=0,state=100,mode=1,contacts=0x4000,airborne=false,rail_family=false}
        local row={sequence="9007199254740993",direction=direction,at=1000,observed_at=1010,
            balance_episode="4",origin=frame,current=table.clone(frame),claimed=false,
            capture={controls={direction=if direction==4 then 6 else 4}}}
        local calls={}
        local status={balance={holding=true,supported=true,episode="4"}}
        if scenario=="claimed" then row.claimed=true
        elseif scenario=="ground" then row.balance_episode="0"
        elseif scenario=="landing" then row.origin=table.clone(frame);row.origin.airborne=true
        elseif scenario=="expired" then row.observed_at=1150
        elseif scenario=="changed" then row.current.contact_revision="9"
        elseif scenario=="lost" then row.lost=true end
        local input=Turn.new(function(control,query)
            assert(control==17 and type(query)=="table")
            return if query.after=="0" then row else nil
        end,function(request)
            table.insert(calls,request)
            return scenario~="refused","native ownership changed"
        end,"0")
        local prefix={tail=row.sequence}
        local ok,why=input:poll(status,prefix)
        assert(ok==(scenario~="lost"))
        assert(#calls==(if scenario=="accepted" or scenario=="refused" then 1 else 0))
        if #calls==1 then
            local request=calls[1]
            assert(request.sequence==row.sequence and request.balance_episode=="4" and request.valid_until==1150)
            assert(request.side==(if direction==1 or direction==4 or direction==7 then "backside" else "frontside"),
                "Pivot direction belongs to original RT, not subsequent LS")
        end
        if ok then
            assert(input:poll(status,prefix) and #calls<2,"one RT cannot execute twice")
        else assert(select(2,input:poll(status,prefix))==why) end
        checks+=1
    end
end
print(checks.." contextual Pivot input checks passed")

-- December 11 capture: rolling, both trucks down, no Manual, stance flag 0x20.
for _,scenario in {"rolling","backside","claimed","pending","releasing","air","rail",
    "one_truck","changed","expired","flip","stale","refused"} do
    local frame={valid=true,owner_episode="4",contact_revision="202",action_revision="259",
        request_flags=32,state=100,mode=1,contacts=0xc000,airborne=false,rail_family=false,
        flip_known=true,flip_id=-1,selection_revision="6",sampled_at=995}
    local row={sequence="37272",direction=if scenario=="backside" then 4 else 0,
        at=1000,observed_at=1030,balance_episode="0",origin=frame,current=table.clone(frame)}
    local status={balance={holding=false,pending=false,releasing=false}}
    if scenario=="claimed" then row.claimed=true
    elseif scenario=="pending" then status.balance.pending=true
    elseif scenario=="releasing" then status.balance.releasing=true
    elseif scenario=="air" then frame.airborne=true
    elseif scenario=="rail" then row.current.rail_family=true
    elseif scenario=="one_truck" then frame.contacts=0x4000;row.current.contacts=0x4000
    elseif scenario=="changed" then row.current.action_revision="260"
    elseif scenario=="expired" then row.observed_at=1150
    elseif scenario=="flip" then frame.flip_id=2
    elseif scenario=="stale" then frame.sampled_at=849 end
    local calls=0
    local input=Turn.new(function(control,query)
        assert(control==17)
        return if query.after=="0" then row else nil
    end,function(request)
        calls+=1
        assert(request.balance_episode==nil and not request.reserve and request.valid_until==1150)
        assert(request.side==(if scenario=="backside" then "backside" else "frontside"))
        return scenario~="refused","native support is not available"
    end,"0")
    for _=1,2 do assert(input:poll(status,{tail=row.sequence})) end
    local expected=scenario=="rolling" or scenario=="backside" or scenario=="refused"
    assert(calls==(if expected then 1 else 0),"ground RT: "..scenario)
end
print("13 ground RT checks passed")

-- A direct RT proposal may race the action or balance publication. Only
-- a final decision can retire it. Preserve its original age and owner.
for _,cause in {"accepted","ignored","refused","missing","no_balance","claimed","different_owner",
        "pending","interrupted","expired_gap","no_candidate","published_later","prefix","invalid_origin"} do
    local origin={valid=true,owner_episode="1",contact_revision="1",action_revision="1",
        request_flags=0,state=100,mode=1,contacts=0xc000,airborne=false,rail_family=false,
        flip_known=true,flip_id=-1,selection_revision="3",sampled_at=110}
    local row={control=17,sequence="9007199254740993",direction=0,at=110,observed_at=160,
        balance_episode="0",origin=origin,current=table.clone(origin),direct_candidate=true}
    local prefix={tail=row.sequence}
    local status={balance={},turn_successor={revision="4",parent=row.sequence}}
    if cause=="ignored" then row.observed_at=260 end
    if cause=="missing" or cause=="published_later" or cause=="expired_gap" then row.current.valid=false end
    if cause=="claimed" then row.claimed=true end
    if cause=="different_owner" then row.current.owner_episode="2" end
    if cause=="invalid_origin" then row.origin.valid=false end
    if cause=="no_balance" then status.balance=nil end
    if cause=="pending" or cause=="no_candidate" then status.balance.pending=true end
    if cause=="no_candidate" then row.direct_candidate=false end
    if cause=="interrupted" then prefix.capture={known=false} end
    if cause=="prefix" then prefix.tail="0" end
    local calls,declines,records=0,0,0
    local input=Turn.new(function(control,query)
        assert(control==17)
        return if query.after=="0" then row else nil
    end,function(request)
        assert(request.control==17 and request.sequence==row.sequence and request.valid_until==260)
        assert(not request.balance_episode and not request.reserve)
        if request.decline then declines+=1;return true end
        calls+=1;return cause~="refused","native support unavailable"
    end,"0",{api={log=function() end},record=function(_,kind,link)
        if kind=="turn_successor" then records+=1;assert(link.parent==row.sequence) end
    end})
    for _=1,2 do assert(input:poll(status,prefix)) end
    local deferred=cause=="missing" or cause=="no_balance" or cause=="published_later" or
        cause=="expired_gap" or cause=="interrupted" or cause=="prefix"
    if deferred then
        assert(input.cursor=="0" and calls==0 and declines==0,"premature resolution "..cause)
        if cause=="expired_gap" then row.observed_at=260
        else
            row.observed_at=176;row.current.valid=true;status.balance={}
            prefix.tail=row.sequence;prefix.capture={known=true}
        end
        for _=1,2 do assert(input:poll(status,prefix)) end
    end
    assert(input.cursor==row.sequence,"stuck RT "..cause)
    local request=cause=="accepted" or cause=="refused" or (deferred and cause~="expired_gap")
    assert(calls==(if request then 1 else 0),"turn "..cause)
    local decline=cause=="refused" or cause=="pending"
    assert(declines==(if decline then 1 else 0),"decline "..cause)
    assert(records==1,"one successor record "..cause)
end
print("14 one-shot rolling RT decisions, including delayed evidence and explicit refusal")
