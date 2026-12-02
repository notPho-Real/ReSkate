-- One client-side adapter for the original native physics/input journals.
-- Recognition stays in Lua; program_turn alone owns native turn admission.
local Takeoff=require("vert_takeoff")
local Ramp=require("ramp_support")
local Trigger=require("vert_trigger")
local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
function Input.new(read,turn,cursor)
    assert(type(read)=="function" and type(turn)=="function" and type(cursor)=="string",
        "original input and supported-turn APIs are required")
    return setmetatable({read=read,turn=turn,controller=Takeoff.new(),
        cursors={[16]=cursor,[17]=cursor},pending=nil,completed=nil},Input)
end
function Input:observe(rows)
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
end
function Input:request(receipt,decision)
    local prior=self.pending
    local side=if prior then prior.side else
        (if receipt.capture.controls.direction==1 or receipt.capture.controls.direction==4
            or receipt.capture.controls.direction==7 then "backside" else "frontside")
    local deadline=if prior then math.min(prior.deadline,decision.deadline) else decision.deadline
    -- The native reservation is already consumed and independently expires.
    -- Further observations can shorten our deadline but need no native call.
    if prior and not decision.ready then prior.deadline=deadline;return true end
    local ok,why=self.turn({control=receipt.control,sequence=receipt.sequence,
        valid_until=deadline,side=side,reserve=not decision.ready})
    if not ok then
        -- Do not let an input qualified for landing fall through to setup.
        -- The caller releases the whole program on an ownership disagreement.
        return false,why
    end
    if decision.ready then
        self.completed={control=receipt.control,sequence=receipt.sequence}
        self.pending=nil
    else
        self.pending={control=receipt.control,sequence=receipt.sequence,deadline=deadline,side=side}
    end
    return true
end
function Input:poll(rows)
    self:observe(rows)
    local snapshot=self.read(12)
    if not snapshot or snapshot.lost then return false,"original input ownership was lost" end
    if not snapshot.capture.known then return true,nil,snapshot end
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
            end
            -- Flight recognition is retained here. The generic native AIR
            -- handoff is a separate migration dependency, not a fake turn.
        end
    end
    return true,nil,snapshot
end
return Input
