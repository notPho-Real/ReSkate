local WallplantInput=modules.wallplant_input
local checked=0
local function check(value) assert(value);checked+=1 end
local function fixture(hz)
    local f={now=1000,events={},tail="0",claims=0,requests={},cancels=0,phase="none",state="none"}
    f.native={valid=true,owner_episode="1",contact_revision="2",action_revision="3",
        step="30",sampled_at=1000,state=201,mode=2,contacts=0,airborne=true,rail_family=false,
        airborne_episode="4",air_departure="29",airborne_started_known=true,airborne_started_at=900,
        flip_known=true,flip_id=-1}
    f.capture={known=true,controls={available=true,buttons=0x1000,triggers=0}}
    f.status={physics_cursor={session="7",epoch="9"}}
    local function later(a,b) return #a>#b or (#a==#b and a>b) end
    function f.press(control,selection)
        check(control==12)
        for _,row in f.events do
            if (type(selection)=="table" and later(row.sequence,selection.after)) or selection==row.sequence then
                if type(selection)=="string" then row.claimed=true;f.claims+=1 end
                local value=table.clone(row);value.current=table.clone(f.native)
                value.observed_at=f.now;value.capture=f.capture;return value
            end
        end
    end
    function f.motion(request)
        if not request then f.cancels+=1;f.phase="none";f.state="none";return {status="none",phase="none"} end
        if request.operation=="submit" then
            table.insert(f.requests,request)
            if f.refused then return nil,"native ownership changed" end
            f.sequence=request.sequence;f.state="pending";f.phase="none"
        else check(request.sequence==f.sequence) end
        return {status=f.state,phase=f.phase,sequence=f.sequence,contact="8",
            started_at=1000,finished_at=if f.phase=="released" then 1160 else 0,
            frame=table.clone(f.native),point={0,0,0},normal={1,0,0},anchor={.7,2,0}}
    end
    function f.edge(sequence)
        f.tail=sequence
        local row={sequence=sequence,at=f.now,origin=table.clone(f.native),claimed=false,
            balance_episode="0",lost=false,control=12}
        table.insert(f.events,row);return row
    end
    function f.poll(rows,tail)
        return f.input:poll(rows or {},f.status,{tail=tail or f.tail,lost=false,capture=f.capture})
    end
    function f.advance(ms)
        f.now+=ms or 1000/hz;f.native.sampled_at=f.now
        f.native.step=tostring(tonumber(f.native.step)+1)
    end
    f.input=WallplantInput.new(f.press,f.motion,"0",f.status.physics_cursor)
    return f
end
for _,hz in {30,60,120} do
    local f=fixture(hz)
    f.edge("9007199254740993")
    check(f.poll());check(#f.requests==1 and f.claims==1 and f.input:busy())
    local request=f.requests[1]
    check(request.sequence=="9007199254740993" and request.session=="7" and request.epoch=="9")
    check(request.step=="30" and request.control==12 and request.valid_until==1150)
    check(request.hold_ms==160 and request.cancel_controls==0x3e330)
    check(#request.floor==5 and request.floor[1].to[2]<-6 and request.floor[1].to[2]>-7)
    check(math.abs(request.minimum_clearance-.6096)<1e-6)
    check(math.abs(request.response.vertical_speed-12.7)<1e-6)
    for _=1,4 do check(f.poll()) end
    check(#f.requests==1 and f.claims==1)
    f.phase="holding";f.state="submitted"
    for _=1,math.ceil(.16*hz) do f.advance();check(f.poll()) end
    check(f.input.used and f.input:busy())
    f.phase="released";check(f.poll());check(not f.input:busy())
    -- A contact-free publication after rebound is necessary for repeat entry.
    f.advance(1001)
    f.edge("9007199254740994");check(f.poll());check(#f.requests==1)
    local row={at=f.now,context=f.native,motion={known=true,root_known=true,root_position={3,3,0}},
        contacts={known=false}}
    check(f.poll({row}));check(not f.input.separated)
    row.contacts={known=true,sampled_at=f.now,records={{normal={1,0,0}}}}
    check(f.poll({row}));check(not f.input.separated)
    row.contacts.records={};check(f.poll({row}));check(f.input.separated)
    f.edge("9007199254740995");check(f.poll());check(#f.requests==2 and f.claims==2)
    f.phase="cancelled";f.state="refused";check(f.poll());check(not f.input:busy())
    f.input:stop();check(f.cancels==1)
end
-- Exercise unsynchronised controller/physics clocks, including AC14's 12 ms
-- source age. The SDK permits at most 150 ms from each original observation.
for _,hz in {30,60,120} do
    for _,offset in {1,12,math.floor(1000/hz)} do
        local f=fixture(hz)
        f.now+=offset;f.edge("1")
        check(f.poll());check(#f.requests==1)
        local r=f.requests[1]
        check(r.valid_until==1150 and r.valid_until-f.native.sampled_at<=150)
        check(r.valid_until<=f.events[1].at+150 and r.valid_until>f.now)
    end
    local f=fixture(hz);f.edge("1");f.advance()
    check(f.poll());check(f.requests[1].valid_until==1150)
end
for _,mutate in {
    function(f,row) row.origin.airborne=false;row.origin.state=100 end,
    function(f,row) row.claimed=true end,
    function(f,row) f.native.owner_episode="2" end,
    function(f,row) f.native.action_revision="4" end,
    function(f,row) f.native.airborne_episode="5" end,
    function(f,row) f.native.rail_family=true end,
    function(f,row) f.native.mode=3 end,
    function(f,row) f.native.contacts=0x4000 end,
    function(f,row) f.native.flip_id=1 end,
    function(f,row) f.native.airborne_started_known=false end,
    function(f,row) row.at=800 end,
    function(f,row) f.now=1150 end,
    function(f,row) row.balance_episode="5" end,
    function(f,row) f.status.balance={holding=true} end,
    function(f,row) f.capture.known=false end,
} do
    local f=fixture(60);local row=f.edge("1");mutate(f,row)
    check(f.poll());check(#f.requests==0 and f.claims==0)
end
do
    local f=fixture(60);f.edge("1")
    check(f.poll({},"0"));check(#f.requests==0)
    check(f.poll());check(#f.requests==1)
    f.phase="cancelled";f.state="submitted";check(f.poll());check(not f.input:busy())
    f.refused=true;f.edge("2");check(f.poll());check(f.claims==2)
    check(f.poll());check(#f.requests==2) -- refused input is never replayed
end
do
    local f=fixture(60);local edge=f.edge("1");edge.lost=true
    check(not f.poll());check(#f.requests==0)
end
do
    local f=fixture(60);f.edge("1");check(f.poll())
    f.motion=function() return nil,"release failed" end
    f.input.motion=f.motion
    check(not pcall(f.input.stop,f.input))
end
print("Wallplant original-input, physical-receipt and cancellation checks: "..checked)

-- Ground return resets the previous jump, including nonempty ground contacts.
do
    local f=fixture(60);f.edge("1");check(f.poll())
    f.phase="holding";f.state="submitted";check(f.poll())
    local ground=table.clone(f.native)
    ground.step="31";ground.airborne=false;ground.state=100;ground.contacts=0xc000
    check(f.poll({{at=1200,context=ground}}));check(f.input.used~=nil)
    f.phase="released";check(f.poll())
    ground.valid=false
    check(f.poll({{at=1200,context=ground}}));check(f.input.used~=nil)
    ground.valid=true;ground.contacts=0x4000
    check(f.poll({{at=1200,context=ground}}));check(f.input.used~=nil)
    ground.contacts=0xc000
    check(f.poll({{at=1200,context=ground}}));check(f.input.used==nil)
    f.advance(1200);f.native.airborne_episode="5";f.native.air_departure="31"
    f.edge("2");check(f.poll());check(#f.requests==2)
end

-- Owner incident 1: an original airborne A at Ollie completion was discarded.
-- Only the same selection's single completion revision can bridge the sample.
for _,fault in {"none","selection","two_revisions","other_flip","mode","stance"} do
    local f=fixture(60)
    f.native.flip_id=1;f.native.selection_revision="2";f.native.request_flags=0
    local edge=f.edge("338")
    f.native.flip_id=-1;f.native.action_revision="4"
    if fault=="selection" then f.native.selection_revision="3"
    elseif fault=="two_revisions" then f.native.action_revision="5"
    elseif fault=="other_flip" then edge.origin.flip_id=2
    elseif fault=="mode" then f.native.mode=1
    elseif fault=="stance" then f.native.request_flags=32 end
    check(f.poll())
    check(#f.requests==(if fault=="none" then 1 else 0))
end
