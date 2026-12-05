-- One client-side adapter for the original native physics/input journals.
-- Recognition stays in Lua; program_turn alone owns native turn admission.
local Takeoff=require("vert_takeoff")
local Ramp=require("ramp_support")
local Trigger=require("vert_trigger")
local Flight=require("vert_flight")
local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
function Input.new(read,turn,cursor,query,binding,motion,transfer)
    assert(type(read)=="function" and type(turn)=="function" and type(cursor)=="string",
        "original input and supported-turn APIs are required")
    assert(query==nil or (type(query)=="function" and type(binding)=="table"
        and type(binding.session)=="string" and type(binding.epoch)=="string"),
        "clearance requires the original input session")
    assert(motion==nil or (type(motion)=="function" and type(query)=="function"),
        "native motion requires owned clearance")
    return setmetatable({read=read,turn=turn,query=query,motion=motion,
        binding=if binding then {session=binding.session,epoch=binding.epoch} else nil,
        controller=Takeoff.new(),transfer=transfer,
        cursors={[16]=cursor,[17]=cursor},pending=nil,completed=nil,flight=nil},Input)
end
function Input:observe(rows)
    local ok,why=self:poll_motion()
    if not ok then return false,why end
    for _,row in rows do
        local controller=self.controller
        local publication=Ramp.publication(row,true,false)
        if publication and publication.mismatches==0 then
            controller:observe(publication.observation)
        elseif publication then
            local retained=false
            if not controller.landing_gap then retained=controller:observe_landing_publication(publication) end
            if retained then
                controller:unavailable(publication.at,row.context.owner_episode,true,false)
            elseif not controller:observe_ramp_publication(publication) then
                retained=controller:publication_gap(publication)
                if retained then
                    controller:observe_landing_publication(publication)
                    controller:unavailable(publication.at,row.context.owner_episode,true,false)
                else controller:cancel() end
            end
        else
            controller:unavailable(row.at,row.context.owner_episode,true,false)
        end
    end
    return true
end
function Input:request(receipt,decision)
    local prior=self.pending
    local side=if prior then prior.side else
        (if receipt.capture.controls.direction==1 or receipt.capture.controls.direction==4
            or receipt.capture.controls.direction==7 then "backside" else "frontside")
    local deadline=if prior then math.min(prior.deadline,decision.deadline) else decision.deadline
    if not prior then
        -- Reserve first even when geometry looks ready. A newer native wheel
        -- publication may legitimately refuse execution after this Lua read.
        local ok,why=self.turn({control=receipt.control,sequence=receipt.sequence,
            valid_until=deadline,side=side,reserve=true})
        if not ok then return false,why end
        prior={control=receipt.control,sequence=receipt.sequence,deadline=deadline,side=side}
        self.pending=prior
    end
    prior.deadline=deadline
    if not decision.ready then return true end
    -- Retry only on a new original frame, never on repeated UI callbacks.
    if prior.attempted_step==receipt.current.step then return true end
    prior.attempted_step=receipt.current.step
    local ok,why=self.turn({control=receipt.control,sequence=receipt.sequence,
        valid_until=deadline,side=side,reserve=false})
    if not ok then
        if why=="native support is not available" then return true end
        -- Ownership/provenance failure cannot fall through to ground setup.
        return false,why
    end
    self.completed={control=receipt.control,sequence=receipt.sequence}
    self.pending=nil
    return true
end
-- Claim through the same SDK journal as setup and landing. The returned
-- current frame may have advanced since qualification, so requalify before
-- retaining a flight request. A claimed edge never becomes a landing command.
-- This reserves input only; neither the claim nor request grants native AIR.
function Input:request_flight(receipt)
    local claimed=self.read(receipt.control,receipt.sequence)
    if not claimed or claimed.lost or not claimed.claimed
        or claimed.control~=receipt.control or claimed.sequence~=receipt.sequence
        or claimed.at~=receipt.at then return false,"original flight input ownership was lost" end
    self.completed={control=claimed.control,sequence=claimed.sequence}
    local decision=Trigger.qualify(self.controller,claimed,"transfer")
    if not decision then return true end
    if not self.controller:request(claimed.current,claimed.observed_at,claimed.at,claimed.sequence) then
        return false,"original flight context is unavailable"
    end
    self.flight={control=claimed.control,sequence=claimed.sequence,deadline=decision.deadline}
    self.query_attempted_step=nil
    return true
end
-- Geometry alone grants no motion. The separate native submission receipt
-- changes flight ownership; cancellation never releases its physical input claim.
function Input:cancel_clearance()
    if self.transfer then self.transfer:cancel() end
    if self.query then
        local result=self.query(nil)
        if not result or result.status~="cancelled" then return false,"native clearance cleanup failed" end
    end
    self.clearance=nil
    return true
end
local function identity(value)
    return type(value)=="string" and value:match("^[1-9]%d*$")~=nil
        and (#value<20 or (#value==20 and value<="18446744073709551615"))
end
function Input:finish_motion(receipt)
    local held=self.motion_pending
    if not held or not receipt or receipt.ticket~=held.ticket or receipt.sequence~=held.sequence
        or (receipt.status~="pending" and receipt.status~="submitted" and receipt.status~="refused") then
        return false,"native motion receipt changed"
    end
    if receipt.status=="pending" then return true end
    if receipt.status=="submitted" then
        local admitted=if held.plan.action=="level_out" then self.controller:submitted_owned_level_out(receipt,held)
            else self.controller:submitted_owned_flight(receipt,held)
        if not admitted then
            return false,"native motion submission cannot be correlated"
        end
    else self.controller:retire_owned_motion() end
    self.motion_pending=nil;self.flight=nil
    return self:cancel_clearance()
end
function Input:poll_motion()
    if not self.motion_pending then return true end
    return self:finish_motion(self.motion({operation="poll",ticket=self.motion_pending.ticket}))
end
function Input:submit_flight()
    local held=self.clearance
    if not self.motion or not held or not held.ready or held.attempted then return true end
    -- Retire the attempt before crossing the API. A refused or interrupted
    -- request cannot retry the same original edge on another physics step.
    held.attempted=true;self.motion_pending=held
    local request={operation="submit",ticket=held.ticket,
        velocity=table.clone(held.plan.velocity),gravity=held.gravity,
        limits={elapsed=.05,cadence=.00001,velocity=.3,position=.25},
        cancel_controls=0xf030}
    if held.plan.action~="level_out" then
        request.alignment={normal=table.clone(held.plan.normal),radians_per_second=2.5,milliseconds=2500}
    end
    local receipt=self.motion(request)
    if not receipt then
        self.motion_pending=nil;self.flight=nil;self.controller:retire_owned_motion()
        return self:cancel_clearance()
    end
    return self:finish_motion(receipt)
end
function Input:query_flight(snapshot)
    if not self.query or self.motion_pending then return true end
    local controller,flight=self.controller,self.flight
    local now=snapshot.observed_at
    if self.transfer then
        if not flight then self.transfer:prepare(snapshot,controller);return true end
        local held,status=self.transfer:poll(snapshot,flight,controller)
        if status=="pending" then return true end
        if not held or not controller:stage(held.plan,held.source,now,held.gravity) then
            self.flight=nil;controller:retire_owned_motion()
            return self:cancel_clearance()
        end
        self.clearance=held
        return self:submit_flight()
    end
    local held=self.clearance
    if held and (not flight or held.sequence~=flight.sequence or now>=held.deadline
        or not controller:pending(snapshot.current,now)) then
        controller.plan=nil
        local ok,why=self:cancel_clearance()
        if not ok then return false,why end
        held=nil
    end
    if not flight or not controller:pending(snapshot.current,now) then return true end
    if held and held.ready then return self:submit_flight() end
    local request
    if held then request={operation="poll",ticket=held.ticket}
    else
        local previous=controller.previous
        if not previous or not previous.native or not previous.native.flip_known
            or previous.native.flip_id~=-1 or previous.native.state~=201
            or previous.native.contacts~=0 or previous.native.rail_family
            or previous.native.step~=snapshot.current.step
            or self.query_attempted_step==previous.native.step then return true end
        self.query_attempted_step=previous.native.step
        local source={native=table.clone(previous.native),position=table.clone(previous.position),
            velocity=table.clone(previous.velocity),seconds=previous.seconds}
        local direction=controller:direction()
        local plan=Flight.level_out(source.velocity,direction)
        local gravity=controller:gravity()
        if not plan then return true end
        -- Retain the accepted immediate .2-second footprint, including at apex
        -- when gravity is not measured. Do not extrapolate a guessed landing.
        local rays=Flight.clearance_segments(source.position,plan.velocity,gravity,.2,direction)
        local deadline=math.min(flight.deadline,source.native.sampled_at+50)
        if not rays or now>=deadline then return true end
        held={sequence=flight.sequence,source=source,plan=plan,gravity=gravity,
            count=#rays,completed=0,deadline=deadline}
        self.clearance=held
        request={operation="begin",session=self.binding.session,epoch=self.binding.epoch,
            control=flight.control,sequence=flight.sequence,step=source.native.step,
            valid_until=deadline,rays=rays}
    end
    local result=self.query(request)
    if not result then
        -- Obstruction, expired geometry or a busy publisher withdraws only this
        -- proposal. Another original step may retry within the same input clock.
        controller.plan=nil
        return self:cancel_clearance()
    end
    local completed=result.completed
    if not identity(result.ticket) or (held.ticket and held.ticket~=result.ticket)
        or result.count~=held.count or type(completed)~="number" or completed%1~=0
        or completed<held.completed or completed>held.count
        or (result.status~="pending" and result.status~="clear")
        or (result.status=="clear")~=(completed==held.count) then
        return false,"native clearance receipt changed"
    end
    held.ticket=result.ticket;held.completed=completed
    if result.status=="clear" then
        held.plan.clear=true
        if not controller:stage(held.plan,held.source,now,held.gravity) then
            return self:cancel_clearance()
        end
        held.ready=true
        return self:submit_flight()
    end
    return true
end
function Input:poll(rows)
    local observed,observation_why=self:observe(rows)
    if not observed then return false,observation_why end
    local snapshot=self.read(12)
    if not snapshot or snapshot.lost then return false,"original input ownership was lost" end
    if not snapshot.capture.known then return true,nil,snapshot end
    if self.flight and not self.motion_pending then
        local controller=self.controller
        if snapshot.observed_at>self.flight.deadline then
            -- Use the retained controller's expiry path; do not restart the
            -- original request clock or discard valid native landing history.
            local previous=controller.previous
            controller:consume(snapshot.current,previous and previous.seconds or 0,
                snapshot.observed_at,previous and previous.velocity or {0,0,0})
        end
        if not controller:pending(snapshot.current,snapshot.observed_at) then self.flight=nil end
    end
    local cutoff=snapshot.tail
    if self.pending then
        local pending=self.pending
        local receipt=self.read(pending.control)
        if not receipt or receipt.lost then return false,"original trigger ownership was lost" end
        if receipt.sequence~=pending.sequence then self.pending=nil
        else
            local decision=Trigger.qualify(self.controller,receipt,"landing",pending.deadline)
            if decision and receipt.observed_at<pending.deadline then
                local ok,why=self:request(receipt,decision)
                if not ok then return false,why end
            else self.pending=nil end -- SDK expiry/cancellation never unconsumes the edge.
        end
    end
    local events={}
    for _,control in {16,17} do
        for _=1,100 do
            local receipt=self.read(control,{after=self.cursors[control]})
            if not receipt then break end
            if receipt.lost or receipt.sequence=="0" then return false,"original trigger history was lost" end
            if later(receipt.sequence,cutoff) then break end
            self.cursors[control]=receipt.cursor
            table.insert(events,receipt)
        end
        if later(cutoff,self.cursors[control]) then self.cursors[control]=cutoff end
    end
    table.sort(events,function(a,b) return later(b.sequence,a.sequence) end)
    for _,receipt in events do
        local pending,completed=self.pending,self.completed
        if not receipt.claimed and not (pending and pending.sequence==receipt.sequence)
            and not (completed and completed.sequence==receipt.sequence) then
            local decision=Trigger.qualify(self.controller,receipt)
            if decision and decision.owner=="landing" then
                if pending then return false,"another original landing input is already reserved" end
                local ok,why=self:request(receipt,decision)
                if not ok then return false,why end
            elseif decision and decision.owner=="transfer" then
                local ok,why=self:request_flight(receipt)
                if not ok then return false,why end
            end
        end
    end
    local ok,why=self:query_flight(snapshot)
    if not ok then return false,why end
    return true,nil,snapshot
end
return Input
