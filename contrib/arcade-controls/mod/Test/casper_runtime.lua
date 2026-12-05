-- Drive the actual Program/Manual/Casper composition. Only the native services
-- and live-pose authoring are fixtures; these checks do not claim game physics.
for _,hz in {30,60,120} do
    local now,step,serial=1000,0,0
    local rows,events,claims={}, {}, {}
    local tail="0"
    local native={valid=true,owner_episode="1",contact_revision="2",action_revision="3",
        mode_revision="4",step="1",sampled_at=now,state=100,mode=1,contacts=0x4000,
        request_flags=0,airborne=false,rail_family=false}
    local balance={input_sequence="42",episode="5",direction=-1,holding=true,supported=true,
        pending=false,releasing=false}
    local original={known=true,at=now,controls={available=true,buttons=0,triggers=0,
        direction=0,stick_buttons=0,pad_buttons=0}}
    local status={enabled=true,activation_cursor="0",
        physics_cursor={session="1",epoch="1",after="0"},balance=balance,gesture_press="0"}
    local ticket,at,clip,turn
    local stops,drag_writes,drag_releases,turns=0,0,0,0
    local drag,ready=false,false
    local conflicts=0
    local client_gap=false
    local animation={
        game_clips=function() return nil,"loading" end,info=function() error("not loaded") end,
    mirror=function() error("not loaded") end,begin_contact=function() error("no physical contact") end,
    end_contact=function() error("no contact clip") end,

        prepare_controlled=function() return ticket==nil end,
        snapshot=function() error("seed authoring separately covered") end,
        begin_controlled=function(handle)
            assert(not ticket);serial+=1;ticket=tostring(serial);at=0;clip=handle;return ticket
        end,
        step_controlled=function(value,handle,time,rotation)
            assert(value==ticket);clip=handle;at=time;turn=rotation;return true
        end,
        controlled_frame=function(value)
            if value~=ticket then return nil end
            return {sequence=tostring(step),current_clip=true,at=at,age=0}
        end,
        end_controlled=function(value) assert(value==ticket);ticket=nil;stops+=1 end,
        join=function(destination) return destination..":joined" end,
        forget=function() end,
    }
    local function later(a,b) return #a>#b or (#a==#b and a>b) end
    local function prefix()
        local current=table.clone(native)
        if client_gap then current.valid=false end
        return {capture=original,current=current,origin=native,observed_at=now,tail=tail,
            sequence="0",cursor=tail,at=0,claimed=false,released=false,
            release_sequence="0",release_at=0,lost=false}
    end
    local api={
        program=function() return true end,
        program_status=function() return status end,
        program_press=function(control,selection)
            local chosen
            for _,row in events do
                if row.control==control then
                    if type(selection)=="table" and later(row.sequence,selection.after) then chosen=row;break
                    elseif selection==row.sequence then chosen=row;break
                    elseif selection==nil then chosen=row end
                end
            end
            if not chosen then return if selection==nil then prefix() else nil end
            if type(selection)=="string" then
                assert(not chosen.claimed,"one owner per physical input")
                chosen.claimed=true;table.insert(claims,chosen.sequence)
            end
            local result=table.clone(chosen)
            result.current=native;result.capture=original;result.tail=tail;result.observed_at=now
            return result
        end,
        program_steps=function(cursor)
            local page={}
            for _,row in rows do if later(row.sequence,cursor.after) then table.insert(page,row) end end
            return {status="ready",lost="0",rows=page,
                cursor={session="1",epoch="1",after=tostring(step)}}
        end,
        program_hold=function(kind,active)
            if kind=="balance_input" then ready=active end
            return true
        end,
        program_contact_motion=function(request) assert(request==nil);return {status="none",phase="none"} end,
        program_resistance=function(request)
            if request then
                assert(ticket and request.animation_ticket==ticket and request.balance_episode=="5"
                    and request.input_sequence=="42" and #request.materials==20)
                drag=true;drag_writes+=1
            else drag=false;drag_releases+=1 end
            return true
        end,
        program_decide=function() error("no launch input in this fixture") end,
        program_end_balance=function() error("no balance endpoint") end,
        program_turn=function() turns+=1;return true end,
    }
    local game=Program.new(api,{motion=function() error("Manual owns travel") end},nil,animation,{frame=function() return nil end})
    assert(game:start(0))
    local clips={
        entry={handle="entry",duration=15,frames=2,joints=1},
        flip_exit={handle="flip",duration=.5,frames=2,joints=1},
        direct_exit={handle="direct",duration=.3,frames=2,joints=1},
        range={start=.3,finish=.7,idle_amplitude=.02,edge_amplitude=.04}}
    local prepared={clips=clips}
    function prepared:poll(c) return if c.manual_admitted and c.enabled then clips else nil end
    function prepared:entry() return clips end
    function prepared:cancel() assert(not ticket,"release animation before its resources");return true end
    game.casper.seed=prepared
    local function tick()
        step+=1;now=1000+step*1000/hz
        native=table.clone(native);native.step=tostring(step);native.sampled_at=now
        original=table.clone(original);original.at=now;original.context=native
        original.controls=table.clone(original.controls)
        original.controls.buttons=bit32.bor(conflicts,if game.balance_input.model.lean+game.balance_input.model.speed*8>0 then 2 else 1)
        table.insert(rows,{sequence=tostring(step),at=now,seconds=1/hz,
            context=native,input=original,balance=table.clone(balance),
            motion={known=true,velocity={0,0,2},board_position={0,0,0},
                board_up={0,1,0},board_forward={0,0,1}}})
        assert(game:poll()=="normal" and game.active,game.failure)
    end
    local function press(control)
        tail=tostring(tonumber(tail)+1)
        table.insert(events,{control=control,sequence=tail,cursor=tail,at=now,origin=table.clone(native),
            balance_episode="5",claimed=false,released=true,release_sequence=tail,release_at=now,
            release_origin=table.clone(native),direction=0})
        return tail
    end
    local function publication_gap()
        local saved_native,saved_original,saved_now=native,original,now
        local held_ticket,held_phase,elapsed,count,writes=ticket,game.casper.phase.phase,
            game.casper.phase.elapsed,#claims,drag_writes
        for _,capture_gap in {false,true} do
            native=table.clone(saved_native);native.valid=false
            original=table.clone(saved_original);original.context=table.clone(saved_native)
            original.context.valid=not capture_gap
            for callback=1,3 do
                -- Several client callbacks may observe the same physical step.
                now=saved_now
                game:poll()
                assert(game.active,game.failure)
                assert(ticket==held_ticket and game.casper.phase.phase==held_phase,
                    "an unavailable client action must not destroy an authenticated Casper phase")
                assert(game.casper.phase.elapsed==elapsed and #claims==count and drag_writes==writes,
                    "publication gaps neither advance animation nor claim input or renew physical drag")
            end
        end
        native,original,now=saved_native,saved_original,saved_now
    end
    tick();tick()
    assert(ready and not ticket and not drag,"prepared balance alone does not play or drag")
    local first=press(14);tick();local last=press(15);tick()
    assert(ticket and game.casper.phase.phase=="entry" and drag and #claims==2)
    publication_gap()
    assert(claims[1]==first and claims[2]==last)
    local elapsed=game.casper.phase.elapsed
    assert(game:poll()=="normal" and game.casper.phase.elapsed==elapsed,
        "extra client callbacks cannot advance the original physics clock")
    for _=1,math.ceil(hz*.5) do tick() end
    assert(game.casper.phase.phase=="hold" and game:balance().active)
    publication_gap()
    local original_ticket=ticket
    client_gap=true
    for _=1,3 do tick() end
    assert(ticket==original_ticket and game.casper.phase.phase=="hold",
        "fresh original physics can continue an owned hold before client action publication")
    client_gap=false
    tick()
    for _,control in {16,17} do
        original.controls=table.clone(original.controls)
        original.controls.triggers=if control==16 then 1 else 2
        local previous_turn=turn
        local edge=press(control);tick()
        assert(claims[#claims]==edge and turns==0,"rotation edge cannot also select setup or Pivot")
        for _=1,3 do tick() end
        assert(turn and turn~=previous_turn)
        original.controls=table.clone(original.controls);original.controls.triggers=0;tick()
    end
    for _=1,3*hz do tick() end
    assert(game.casper.phase.phase=="hold" and game:balance().elapsed>=3
        and ticket and drag,"three seconds is a minimum, never a phase timeout")
    local flip_first=press(14);tick();local flip_last=press(14);tick()
    assert(game.casper.phase.phase=="flip_exit" and claims[#claims-1]==flip_first
        and claims[#claims]==flip_last)
    publication_gap()
    for _=1,hz do tick() end
    assert(game.casper.phase.phase=="manual" and not ticket and not drag and game:balance().active)
    local entry_credit,flip_credit=0,0
    for _,credit in game.casper.credits do
        if credit.performed=="casper" then entry_credit+=1 end
        if credit.performed=="casper_flip" then flip_credit+=1 end
        assert(credit.owner_episode=="1" and credit.balance_episode=="5")
    end
    assert(entry_credit==1 and flip_credit==1,"acknowledged phases produce unique custom-model receipts")
    assert(drag_writes>0 and drag_releases>0 and stops==1)
    local held=game.casper.credits[1].seconds
    assert(game.casper.custom_points==750+math.floor(held*100+1e-5)
        and game.casper.custom_actions==2,"retained custom scoring never claims native banking")
    -- An original A level cancels the custom phase before launch arbitration;
    -- ordinary A launch identity/execution is covered by the launch fixtures.
    press(14);tick();press(15);tick()
    assert(ticket and drag)
    conflicts=0x1000;tick()
    assert(not ticket and not drag and not ready and game:balance().active)
    conflicts=0;tick()
    -- A fresh normal exit keeps the underlying balance and HUD active.
    press(14);tick();press(15);tick()
    for _=1,hz do tick() end
    assert(game:balance().trick=="Casper")
    press(14);tick();press(15);tick()
    assert(game.casper.phase.phase=="direct_exit" and not drag)
    publication_gap()
    for _=1,hz do tick() end
    assert(not ticket and not drag and game:balance().active and game:balance().trick==nil)
    for _,fault in {"expired","clock","unknown","controls","future_input","stale_input",
        "launch","episode","input","pose","support","holding","release","meter","inactive",
        "player","captured_owner","captured_flags","captured_support","live_owner"} do
        press(14);tick();press(15);tick()
        assert(ticket and drag)
        local saved_native,saved_original,saved_balance,saved_now=native,original,balance,now
        local saved_frame=animation.controlled_frame
        native=table.clone(native);native.valid=false
        original=table.clone(original);original.controls=table.clone(original.controls)
        original.context=table.clone(original.context)
        balance=table.clone(balance);status.balance=balance
        local view=game:balance()
        if fault=="expired" then now+=151;original.at=now
        elseif fault=="clock" then now-=1
        elseif fault=="unknown" then original.known=false
        elseif fault=="controls" then original.controls.available=false
        elseif fault=="future_input" then original.at=now+1
        elseif fault=="stale_input" then original.at=now-151
        elseif fault=="launch" then original.controls.buttons=0x1000
        elseif fault=="episode" then balance.episode="99"
        elseif fault=="input" then balance.input_sequence="99"
        elseif fault=="pose" then balance.direction=1
        elseif fault=="support" then balance.supported=false
        elseif fault=="holding" then balance.holding=false
        elseif fault=="release" then balance.releasing=true
        elseif fault=="meter" then view.position=0/0
        elseif fault=="inactive" then view.active=false
        elseif fault=="player" then animation.controlled_frame=function() return nil end
        elseif fault=="captured_owner" then original.context.owner_episode="99"
        elseif fault=="captured_flags" then original.context.request_flags=0x40
        elseif fault=="captured_support" then original.context.contacts=0
        elseif fault=="live_owner" then native.valid=true;native.owner_episode="99" end
        assert(game.casper:poll(status,prefix(),view))
        assert(not ticket and not drag,"a publication gap cannot hide cancellation: "..fault)
        native,original,balance,now=saved_native,saved_original,saved_balance,saved_now
        status.balance=balance;animation.controlled_frame=saved_frame
        tick()
    end
    -- OFF during an owned hold releases the player, reservation and drag.
    press(14);tick();press(15);tick()
    assert(ticket and drag)
    assert(game:stop() and not ready and not ticket and not drag)
end
print("Composed Manual/Casper/Flip/Manual ownership and original-step checks passed at 30/60/120 Hz")
