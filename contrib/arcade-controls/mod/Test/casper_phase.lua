
local clock_checks=0
for episode,case in cases.clock do
    local live,serial=nil,0
    local rendered,ack=0,true
    local api={}
    function api.begin_controlled(clip)
        assert(not live,"single player")
        serial+=1;live=tostring(serial);return live
    end
    function api.controlled_frame(ticket)
        if ticket~=live then return nil end
        return {sequence=if ack then "1" else "0",current_clip=ack,at=rendered,age=0}
    end
    function api.step_controlled(ticket,clip,at,turn) return ticket==live end
    function api.end_controlled(ticket) if ticket==live then live=nil end end
    function api.join(destination,source,at) return destination..":joined" end
    function api.forget(clip) end
    local phase=Phase.new(api)
    local clips={
        entry={handle="entry",duration=15,frames=2,joints=1},
        flip_exit={handle="flip",duration=.5,frames=2,joints=1},
        direct_exit={handle="direct",duration=.3,frames=2,joints=1},
        range={start=.3,finish=.7,idle_amplitude=.02,edge_amplitude=.04},
    }
    local function request(context,selection)
        local n=context.native
        local command={
            action=if selection=="entry" then "balance_branch_one"
                elseif selection=="flip_exit" then "balance_variant" else "balance_return",
            variant=if selection=="entry" then 2 elseif selection=="flip_exit" then 42 else 0,
            context="balance",balance_origin=if selection=="entry" then 0 else 2,
            owner_episode=n.owner_episode,contact_revision=n.contact_revision,action_revision=n.action_revision,
        }
        return phase:request(context,command,clips)
    end
    assert(request(case.context,"entry"))
    for index,event in case.events do
        if event.ask~="none" then
            assert(request(event.context,event.ask)==event.requested,"clock request "..episode.."/"..index)
        end
        rendered,ack=event.rendered,event.ack
        local result=phase:step(event.context,event.seconds,{0,0,5})
        local where=episode.."/"..index
        assert(phase.phase==event.phase,"phase "..where..": "..phase.phase.." vs "..event.phase)
        assert(math.abs(phase.at-event.at)<.00001,"sample "..where..": "..phase.at.." vs "..event.at)
        assert(math.abs(phase:display_turn()-event.turn)<.00001,"turn "..where)
        assert((result.admitted==true)==event.admitted,"admission "..where)
        assert((result.performed or "none")==event.performed,"completion "..where)
        assert(math.abs((result.held_seconds or 0)-event.held)<.000001,"held "..where)
        assert(math.abs((result.z or 0)-event.drag)<.000002,"drag "..where)
        clock_checks+=1
    end
    phase:cancel();assert(live==nil,"owned cleanup")
end
print(clock_checks.." original-step Casper phase comparisons passed; physical connection remains separate")

-- Generic service refusal/owner replacement never yields a physical or scoring
-- proposal. Stop is idempotent and only releases the ticket this phase acquired.
do
    local active,allow=true,true
    local releases=0
    local api={
        begin_controlled=function() return "9007199254740993" end,
        controlled_frame=function() return if active then {sequence="0",current_clip=false,at=0} else nil end,
        step_controlled=function() return allow end,
        end_controlled=function(ticket) assert(ticket=="9007199254740993");releases+=1 end,
        join=function() return "joined" end,forget=function() end,
    }
    local phase=Phase.new(api)
    local c=table.clone(cases.clock[1].context);c.native=table.clone(c.native)
    local clips={entry={handle="entry",duration=15,frames=2,joints=1}}
    local request={action="balance_branch_one",variant=2,context="balance",balance_origin=0,
        owner_episode=c.native.owner_episode,contact_revision=c.native.contact_revision,action_revision=c.native.action_revision}
    assert(phase:request(c,request,clips))
    assert(phase:refresh_pending_entry(c,clips),"refresh live proportions before first original step")
    local row=cases.clock[1].events[1]
    local first=phase:step(row.context,row.seconds,{0,0,5})
    assert(first.admitted and first.performed==nil,"no unrendered credit")
    assert(not phase:refresh_pending_entry(row.context,clips),"cannot rewrite a started entry")
    allow=false
    local next=cases.clock[1].events[2]
    assert(not phase:step(next.context,next.seconds,{0,0,5}).admitted and phase.phase=="manual")
    assert(releases==1,"refused step relinquishes exactly its own player")
    phase:cancel();assert(releases==1)
    assert(phase:request(c,request,clips))
    active=false
    assert(not phase:step(row.context,row.seconds,{0,0,5}).admitted and phase.phase=="manual")
    assert(releases==2,"lost playback cannot continue physical proposals")
end

-- A native clip-cache or authoring refusal does not cancel the existing hold.
do
    local stops,forgets=0,0
    local api={
        begin_controlled=function() return "1" end,
        controlled_frame=function() return {sequence="1",current_clip=true,at=1} end,
        step_controlled=function() return true end,
        end_controlled=function() stops+=1 end,
        join=function() error("clip cache exhausted") end,
        forget=function() forgets+=1 end,
    }
    local phase=Phase.new(api)
    local c=cases.clock[1].context
    local clips={entry={handle="entry",duration=15,frames=2,joints=1},
        flip_exit={handle="flip",duration=.5,frames=2,joints=1}}
    local function request(context,action,variant,branch)
        local n=context.native
        return {action=action,variant=variant,balance_origin=branch,context="balance",
            owner_episode=n.owner_episode,contact_revision=n.contact_revision,action_revision=n.action_revision}
    end
    assert(phase:request(c,request(c,"balance_branch_one",2,0),clips))
    for i=1,20 do
        local row=cases.clock[1].events[i]
        assert(phase:step(row.context,row.seconds,{0,0,5}).admitted)
        c=row.context
    end
    assert(phase.phase=="hold")
    for _,prepare in {function() error("clip cache exhausted") end,function() return nil end} do
        api.join=prepare
        local ok,why=phase:request(c,request(c,"balance_variant",42,2),clips)
        assert(not ok and why=="unsupported" and phase.phase=="hold" and phase.ticket=="1")
        assert(stops==0 and forgets==0,"refused preparation leaves the live hold untouched")
    end
    phase:cancel();assert(stops==1)
end


-- Failed native cleanup must remain retryable and block a second player.
do
    local stop_fails,forget_fails=true,true
    local stopped,forgotten,starts=0,0,0
    local phase=Phase.new({
        begin_controlled=function() starts+=1;return "new" end,
        controlled_frame=function() return nil end,
        step_controlled=function() return false end,
        end_controlled=function(ticket)
            assert(ticket=="owned")
            stopped+=1
            if stop_fails then error("stop refused") end
        end,
        join=function() return "joined" end,
        forget=function(clip)
            assert(clip=="joined");forgotten+=1
            if forget_fails then error("cache release refused") end
        end,
    })
    phase.ticket="owned";phase.joined="joined";phase.phase="hold"
    assert(not pcall(phase.cancel,phase))
    assert(phase.ticket=="owned" and phase.joined=="joined" and forgotten==0)
    local ok,why=phase:request({}, {}, {})
    assert(not ok and why=="cleanup_pending" and starts==0)
    stop_fails=false
    assert(not pcall(phase.cancel,phase))
    assert(phase.ticket==nil and phase.joined=="joined" and stopped==2 and forgotten==1)
    forget_fails=false
    phase:cancel()
    assert(not phase.cleanup_pending and phase.joined==nil and stopped==2 and forgotten==2)
    phase:cancel()
    assert(stopped==2 and forgotten==2,"completed cleanup is idempotent")
end


do
    local context=table.clone(cases.clock[1].context)
    context.manual_input_sequence="18446744073709551615"
    local request=assert(Casper.resistance_request(context))
    assert(request.input_sequence==context.manual_input_sequence and request.balance_episode==context.manual_episode)
    assert(math.abs(request.linear-6)<.000001 and #request.materials==20)
    local labels={}
    for _,entry in request.materials do
        assert(not labels[entry.material] and table.isfrozen(entry))
        labels[entry.material]=entry.linear
    end
    assert(math.abs(labels.Asphalt-8)<.000001 and math.abs(labels.Wood_Thin_Smooth-3)<.000001)
    assert(math.abs(labels.Metal-.75)<.000001 and labels.Unknown==nil and table.isfrozen(request.materials))
    context.manual_admitted=false
    assert(Casper.resistance_request(context)==nil,"a label or clip does not supply physical balance")
end
