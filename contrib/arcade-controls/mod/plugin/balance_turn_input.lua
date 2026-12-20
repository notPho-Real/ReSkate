local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
function Input.new(read,turn,cursor,diagnostic)
    assert(type(read)=="function" and type(turn)=="function" and type(cursor)=="string")
    return setmetatable({read=read,turn=turn,cursor=cursor,diagnostic=diagnostic},Input)
end
-- Vert and Casper claim their presses first. A free riding press can use
-- the native supported turn directly, without reserving a future landing.
local function rolling(frame,at)
    return frame.contacts==0xc000 and frame.flip_known and frame.flip_id==-1
        and frame.selection_revision~="0" and frame.sampled_at<=at and at-frame.sampled_at<=150
end

local function ignored(row,balance,pivot,supported)
    local origin,current=row.origin,row.current
    if row.claimed then return "claimed" end
    if not balance then return "no balance receipt" end
    if row.at>row.observed_at or row.observed_at>=row.at+150 then return "expired" end
    if not origin.valid then return "missing original action" end
    if not current.valid then return "missing current action" end
    if origin.airborne or current.airborne or origin.rail_family or current.rail_family
        or origin.state~=100 or current.state~=100 or origin.mode~=1 or current.mode~=1 then
        return "outside riding state"
    end
    if origin.owner_episode~=current.owner_episode then return "rider changed" end
    if origin.contacts~=current.contacts or origin.contact_revision~=current.contact_revision then
        return "contact changed"
    end
    if origin.action_revision~=current.action_revision or origin.request_flags~=current.request_flags then
        return "action changed"
    end
    if pivot then
        if not supported then return "Manual support changed" end
    elseif balance.holding or balance.pending or balance.releasing then
        return "no original Manual support"
    elseif not rolling(origin,row.at) or not rolling(current,row.observed_at)
        or origin.selection_revision~=current.selection_revision then
        return "no rolling support"
    end
end

-- A request is not physical evidence. Report only the final decision for
-- each original RT edge, independently of the native turn observations.
local function report(diagnostic,row,balance,decision,reason)
    if not diagnostic then return end
    local origin,current=row.origin,row.current
    local detail=if type(reason)=="string" then string.gsub(string.sub(reason,1,96),"%c"," ") else ""
    local data={sequence=row.sequence,decision=decision,reason=detail,direction=row.direction,
        age_ms=row.observed_at-row.at,balance_episode=row.balance_episode,
        supported=balance and balance.supported,episode=balance and balance.episode,
        origin_state=origin.state,current_state=current.state,
        origin_contacts=origin.contacts,current_contacts=current.contacts}
    pcall(function()
        local line=string.format("RT %s %s episode=%s age=%dms state=%s/%s contacts=%s/%s %s",
            row.sequence,decision,row.balance_episode,data.age_ms,tostring(origin.state),
            tostring(current.state),tostring(origin.contacts),tostring(current.contacts),detail)
        diagnostic.api.log(string.sub(line,1,256),"info")
    end)
    pcall(function() diagnostic:record("turn_input",data) end)
end

-- A skipped rolling proposal resolves only the named direct candidate.
-- A claimed or reserved RT belongs to another policy. No native claim is
-- made here and this signal never starts a move or renews its input time.
local function live_direct(row)
    return row.direct_candidate and not row.claimed and row.balance_episode=="0"
        and row.origin.valid and row.at<=row.observed_at and row.observed_at<row.at+150
end
local function decline(self,row)
    -- Expired edges resolve natively. Never decline another rider's
    -- proposal, or treat a publication gap as a final policy decision.
    if not live_direct(row) or not row.current.valid
        or row.origin.owner_episode~=row.current.owner_episode then return end
    local done,why=self.turn({control=17,sequence=row.sequence,valid_until=row.at+150,
        side="frontside",decline=true})
    if not done then report(self.diagnostic,row,nil,"decline_refused",why) end
end
function Input:poll(status,prefix)
    if self.fault then return false,self.fault end
    if not prefix or prefix.lost then
        self.fault="original turn history is unavailable";return false,self.fault
    end
    if prefix.capture and not prefix.capture.known then return true end
    local link=status.turn_successor
    if link and link.revision~=self.revision then
        self.revision=link.revision
        if self.diagnostic then
            pcall(function() self.diagnostic:record("turn_successor",link) end)
        end
    end
    local balance=status.balance
    for _=1,100 do
        local row=self.read(17,{after=self.cursor})
        if not row then break end
        if row.lost or row.sequence=="0" or not later(row.sequence,self.cursor) then
            self.fault="original turn history was lost";return false,self.fault
        end
        if later(row.sequence,prefix.tail) then break end
        local origin,current=row.origin,row.current
        local pivot=row.balance_episode~="0"
        local supported=pivot and balance and balance.holding and balance.supported
            and row.balance_episode==balance.episode
        -- An input read can race action publication. Keep the journal cursor
        -- before an unattempted, supported Manual press until the same owner
        -- can be checked. Never extend its deadline or retag an invalid edge.
        if live_direct(row) and (not balance or not current.valid) then return true end
        if supported and not row.claimed and origin.valid and not current.valid
            and row.at<=row.observed_at and row.observed_at<row.at+150 then return true end
        self.cursor=row.sequence
        local reason=ignored(row,balance,pivot,supported)
        if reason then
            decline(self,row)
            report(self.diagnostic,row,balance,"ignored",reason)
            continue
        end
        local direction=row.direction
        if direction~=0 and direction~=1 and direction~=2 and direction~=3 and direction~=4
            and direction~=6 and direction~=7 and direction~=8 and direction~=9 then
            self.fault="original turn direction is unavailable"
            report(self.diagnostic,row,balance,"ignored",self.fault)
            return false,self.fault
        end
        local accepted,why=self.turn({control=17,sequence=row.sequence,valid_until=row.at+150,
            balance_episode=if pivot then row.balance_episode else nil,
            side=if direction==1 or direction==4 or direction==7
                then "backside" else "frontside"})
        -- A fresh native observation can refuse the old proposal. Retire the
        -- original edge exactly once, without retrying or stopping ordinary riding.
        if not accepted then decline(self,row) end
        self.last_refusal=if accepted then nil else why
        report(self.diagnostic,row,balance,if accepted then "requested" else "refused",self.last_refusal)
    end
    if later(prefix.tail,self.cursor) then self.cursor=prefix.tail end
    return true
end
return Input
