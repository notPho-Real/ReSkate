-- Bounded discovery and final re-query over the existing SDK transaction.
-- Discovery copies are ranking proposals only. The selected patch and crest
-- are reobserved, then retained by the final clearance ticket and native writer.
local Search=require("vert_transfer_search")
local Transfer=require("vert_transfer")
local Flight=require("vert_flight")
local Input={}
Input.__index=Input
function Input.new(query,binding)
    return setmetatable({query=query,binding=binding},Input)
end
function Input:cancel()
    self.thread=nil;self.sequence=nil
end
function Input:source()
    local previous=self.controller.previous
    if not previous or not previous.native or not previous.native.flip_known or previous.native.flip_id~=-1
        or previous.native.state~=201 or previous.native.contacts~=0 or previous.native.rail_family
        or previous.native.step~=self.snapshot.current.step then return nil end
    return {native=table.clone(previous.native),position=table.clone(previous.position),
        velocity=table.clone(previous.velocity),seconds=previous.seconds}
end
function Input:request(operation,rays,retain,deadline,source)
    source=source or self:source()
    if not source or not rays or self.snapshot.observed_at>=deadline then return nil end
    local result=self.query({operation=operation,session=self.binding.session,epoch=self.binding.epoch,
        control=self.flight.control,sequence=self.flight.sequence,step=source.native.step,
        valid_until=deadline,rays=rays,retain_ticket=retain})
    local ticket=result and result.ticket
    local completed=0
    while result do
        if type(ticket)~="string" or ticket=="0" or result.ticket~=ticket or result.count~=#rays
            or type(result.completed)~="number" or result.completed%1~=0
            or result.completed<completed or result.completed>#rays then error("surface transaction receipt changed") end
        completed=result.completed
        if result.status~="pending" then
            local expected=if operation=="observe" then "observed" else "clear"
            if result.status~=expected or completed~=#rays then error("surface transaction completion changed") end
            return result
        end
        if completed==#rays then error("pending surface transaction is complete") end
        coroutine.yield()
        if self.snapshot.observed_at>=deadline then return nil end
        result=self.query({operation="poll",ticket=ticket})
    end
    return nil
end
function Input:run()
    local controller=self.controller
    local direction,gravity=controller:direction(),controller:gravity()
    local patches={}
    if gravity>0 then
        for index=0,24 do
            local source=self:source()
            if not source then return nil end
            local found=self:request("observe",Search.floor_rays(Search.center(source,direction,index)),nil,self.flight.deadline)
            local hit=found and Search.floor(found.surfaces)
            if hit then
                local observed=self:request("observe",Search.patch_rays(hit.point,hit.normal,.5),found.ticket,self.flight.deadline)
                local patch=observed and Search.patch(observed.surfaces,hit.normal)
                if patch then table.insert(patches,patch) end
            end
        end
    end
    local source=self:source()
    if not source then return nil end
    local ranked={}
    for index,patch in patches do
        for _,seconds in {.5,.8,1.1,1.4,1.8} do
            local plan=Transfer.destination(source,controller.origin,patch,direction,gravity,seconds)
            if plan then table.insert(ranked,{patch=patch,seconds=seconds,cost=plan.cost,order=#ranked+1,index=index}) end
        end
    end
    table.sort(ranked,function(a,b) return a.cost<b.cost or (a.cost==b.cost and a.order<b.order) end)
    for _,candidate in ranked do
        -- Never promote the discovery copy into native authority. A fresh
        -- selected footprint gets its own ticket before any motion proposal.
        local observed=self:request("observe",Search.patch_rays(candidate.patch.point,candidate.patch.normal,.5),nil,self.flight.deadline)
        local patch=observed and Search.patch(observed.surfaces,candidate.patch.normal)
        source=self:source()
        if not source then return nil end
        local plan=patch and Transfer.destination(source,controller.origin,patch,direction,gravity,candidate.seconds)
        if not plan then continue end
        local retain=observed.ticket
        local crest={}
        if plan.action~="acid_drop" then
            local crest_result=self:request("observe",Search.crest_rays(source.position,controller.origin.point,plan.landing),retain,self.flight.deadline)
            if not crest_result then continue end
            for first=1,15,5 do
                local samples={}
                for i=first,first+4 do table.insert(samples,crest_result.surfaces[i]) end
                local sample=Search.floor(samples)
                if not sample then break end
                table.insert(crest,sample)
            end
            if not Transfer.crest(controller.origin.point,plan.landing,crest) then continue end
            retain=crest_result.ticket
        end
        -- The physical source is refreshed only by a new original observation,
        -- before computing velocity/rays. Neither geometry nor input is retimed.
        -- Start the72-ray sweep on a fresh callback budget. Spending only the
        -- remainder of discovery's64 casts can otherwise consume three30Hz
        -- callbacks and expire a perfectly valid50ms motion source.
        coroutine.yield()
        source=self:source()
        if not source then return nil end
        plan=Transfer.destination(source,controller.origin,patch,direction,gravity,candidate.seconds)
        if not plan then continue end
        if plan.action~="acid_drop" and #crest~=3 then continue end
        local deadline=math.min(self.flight.deadline,source.native.sampled_at+50)
        local rays=Flight.clearance_segments(source.position,plan.velocity,gravity,candidate.seconds)
        local clear=self:request("begin",rays,retain,deadline,source)
        if clear then
            plan.clear=true;plan.destination=patch;plan.crest=crest
            return {sequence=self.flight.sequence,source=source,plan=plan,gravity=gravity,
                ticket=clear.ticket,count=#rays,completed=#rays,deadline=deadline,ready=true}
        end
    end
    if gravity>0 then coroutine.yield() end
    source=self:source()
    if not source then return nil end
    local plan=Flight.level_out(source.velocity,direction)
    local rays=plan and Flight.clearance_segments(source.position,plan.velocity,gravity,.2,direction)
    local deadline=math.min(self.flight.deadline,source.native.sampled_at+50)
    local clear=self:request("begin",rays,nil,deadline,source)
    if not clear then return nil end
    plan.clear=true
    return {sequence=self.flight.sequence,source=source,plan=plan,gravity=gravity,
        ticket=clear.ticket,count=#rays,completed=#rays,deadline=deadline,ready=true}
end
function Input:poll(snapshot,flight,controller)
    self.snapshot,self.flight,self.controller=snapshot,flight,controller
    if not flight or not controller:pending(snapshot.current,snapshot.observed_at) then self:cancel();return nil,"cancelled" end
    if not self.thread or self.sequence~=flight.sequence then
        self.sequence=flight.sequence
        self.thread=coroutine.create(function() return self:run() end)
    end
    local ok,result=coroutine.resume(self.thread)
    if not ok then self:cancel();error(result) end
    if coroutine.status(self.thread)=="dead" then
        self:cancel();return result,if result then "ready" else "refused"
    end
    return nil,"pending"
end
return Input
