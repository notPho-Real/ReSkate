local function receipt(sequence,episode,direction,supported)
    return {input_sequence=sequence,episode=episode,direction=direction,
        holding=true,supported=supported,pending=false,ended=false}
end
local function row(index,rate,balance,buttons)
    local at=1000+index*1000/rate
    return {at=at,seconds=1/rate,context={valid=true,step=tostring(index)},
        input={known=true,at=at,controls={available=true,buttons=buttons or 0}},balance=balance}
end
for _,rate in {30,60,120} do
    for _,nose in {false,true} do
        local calls={}
        local input=BalanceInput.new(function(kind,active,identity)
            assert(kind=="balance" and identity.input_sequence=="9007199254740993")
            table.insert(calls,active)
            return true
        end,function() error("balanced input cannot bail") end)
        local state=receipt("9007199254740993","1",if nose then 1 else -1,false)
        assert(input:poll({row(1,rate,state)},{balance=state}))
        assert(input:snapshot({balance=state})==nil,"delivery alone is not balance")
        state.supported=true
        for i=1,rate*6 do
            -- Correct against the actual policy's current lean, using the same
            -- original normalized digital buttons as production capture.
            local buttons=if input.model.lean+input.model.speed*8>0 then 2 else 1
            assert(input:poll({row(i+1,rate,state,buttons)},{balance=state}))
            assert(input:snapshot({balance=state}).active)
        end
        assert(input.model.time>5.9 and #calls==rate*6+1,"no three-second gameplay timeout")
        local before=input.model.time
        state.supported=false
        assert(input:poll({row(rate*6+2,rate,state)},{balance=state}))
        assert(input.model.time==before and not input:snapshot({balance=state}).supported,
            "transient missing support cannot add physical balance time")
        state.supported=true
        for _,fault in {"unknown","unavailable","future","stale"} do
            local missing=row(rate*6+3,rate,state)
            if fault=="unknown" then missing.input.known=false
            elseif fault=="unavailable" then missing.input.controls.available=false
            elseif fault=="future" then missing.input.at=missing.at+1
            else missing.input.at=missing.at-151 end
            assert(input:poll({missing},{balance=state}) and input.model.time==before,
                "unavailable original input cannot advance balance dynamics: "..fault)
        end
        assert(input:poll({}, {balance=state}) and input.model.time==before,
            "client-only callbacks renew input without inventing physics")
        state.holding=false
        assert(input:poll({row(rate*6+3,rate,state)},{balance=state}))
        assert(input:snapshot({balance=state})==nil,"Ollie release retires the meter")
    end
end
-- A queued old endpoint must never bail a new actor/gesture or cancel its input.
for _,current_kind in {"same","new_input","unsupported","released"} do
    for _,exit in {"bail","putdown"} do
        local holds,bails={},0
        local input=BalanceInput.new(function(kind,active,identity)
            table.insert(holds,{active,identity.input_sequence});return true
        end,function(outcome,identity)
            table.insert(holds,{false,identity.input_sequence})
            if outcome=="bail" then bails+=1 end
            return true
        end)
        local original=receipt("42","1",-1,true)
        assert(input:poll({row(1,60,original)},{balance=original}))
        input.model.lean=if exit=="bail" then -5000 else 5000
        local current=table.clone(original)
        if current_kind=="new_input" then current.input_sequence="43";current.episode="2"
        elseif current_kind=="unsupported" then current.supported=false
        elseif current_kind=="released" then current.holding=false end
        local before=#holds
        assert(input:poll({row(2,60,original)},{balance=current}))
        assert(bails==(if current_kind=="same" and exit=="bail" then 1 else 0))
        if current_kind=="new_input" then
            assert(holds[#holds][1] and holds[#holds][2]=="43","old endpoint cannot cancel successor input")
        elseif current_kind=="released" then assert(#holds==before)
        else assert(not holds[#holds][1] and holds[#holds][2]=="42") end
        assert(input:poll({}, {balance=current}) and bails<=1,"endpoint side effect is not replayed")
    end
end
local rejected=BalanceInput.new(function() return false,"ownership changed" end,function() error("no bail") end)
local current=receipt("1","1",-1,true)
local ok,why=rejected:poll({}, {balance=current})
assert(not ok and why=="ownership changed","lost lease stops the program instead of replaying input")
print("Original native balance receipts, six-second policy and endpoint ownership checks passed")

-- Closed endpoints must not suppress a different native episode.
do
    local calls={}
    local input=BalanceInput.new(function(_,active) table.insert(calls,active);return true end,
        function() return true end)
    local old=receipt("42","1",-1,true)
    assert(input:poll({row(1,60,old)},{balance=old}))
    input.model.lean=5000
    assert(input:poll({row(2,60,old)},{balance=old}))
    input.model.lean=0;input.model.speed=1;input.model.pressure=0
    local successor=receipt("42","2",-1,true)
    assert(input:poll({row(3,60,successor)},{balance=successor}))
    assert(input:snapshot({balance=successor}).active and calls[#calls],
        "closed old episode cannot suppress successor HUD or release its input")
end
