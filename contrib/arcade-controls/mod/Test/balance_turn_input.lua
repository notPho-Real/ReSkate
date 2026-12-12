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
