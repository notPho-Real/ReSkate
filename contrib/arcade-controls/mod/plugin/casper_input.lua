-- Existing X/Y branch policy over the shared original-input journal. This
-- selects a phase only after claiming its exact footprint. It never creates
-- support, starts an animation, applies drag or credits a native trick.
local Policy=require("casper_balance")
local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function same(a,b)
    return a.valid and b.valid and a.owner_episode==b.owner_episode
        and a.contact_revision==b.contact_revision and a.action_revision==b.action_revision
        and a.request_flags==b.request_flags
end
local function qualified(receipt,context)
    local n=context.native
    return receipt and not receipt.lost and receipt.sequence~="0"
        and receipt.balance_episode==context.manual_episode
        and same(receipt.origin,n) and same(receipt.current,n)
        and receipt.at<=context.now and context.now-receipt.at<=300
        and receipt.origin.state==100 and receipt.origin.mode==1
        and receipt.origin.contacts==n.contacts and not receipt.origin.airborne
        and not receipt.origin.rail_family
end
function Input.new(read,cursor)
    assert(type(read)=="function" and type(cursor)=="string","original input subscription required")
    return setmetatable({read=read,cursors={[14]=cursor,[15]=cursor},triggers={[16]=cursor,[17]=cursor}},Input)
end
function Input:cancel()
    self.first=nil;self.owner=nil;self.episode=nil;self.phase=nil
    self.trigger_context=nil;self.held_triggers=0
    -- Subscription positions survive cancellation: held or previously seen
    -- buttons cannot become a fresh branch after a new balance episode.
end
-- Preserve the retained native trigger lifetime: preheld triggers veto entry;
-- rotation triggers remain reserved through a normal exit until release. This
-- is a request for input arbitration, never permission to write native input.
function Input:observe_controls(context,phase,original)
    local c=table.clone(context)
    local n=c.native
    local known=original and original.known and original.controls and original.controls.available
        and original.at<=c.now and c.now-original.at<=150
    local prior=self.trigger_context
    if not known or not prior or prior.owner_episode~=n.owner_episode
        or prior.manual_episode~=c.manual_episode or prior.request_flags~=n.request_flags
        or prior.manual_pose~=c.manual_pose or c.now<prior.at or c.now-prior.at>150 then
        self.held_triggers=0
    end
    if not known then
        self.trigger_context=nil;c.enabled=false;c.spin_direction=0;c.branch_ready=false
        return c,{branch_ready=false,reserve_controls=0}
    end
    local held=bit32.band(original.controls.triggers,3)
    self.held_triggers=bit32.band(self.held_triggers or 0,held)
    local active=phase~="manual" and phase~="direct_exit"
    local finishing=not active and held~=0 and held==self.held_triggers
    if not active and held~=0 and not finishing then c.enabled=false end
    if not Policy.supported(c) then
        self.held_triggers=0;self.trigger_context=nil;c.spin_direction=0;c.branch_ready=false
        return c,{branch_ready=false,reserve_controls=0}
    end
    if active then self.held_triggers=held end
    self.trigger_context={owner_episode=n.owner_episode,manual_episode=c.manual_episode,
        request_flags=n.request_flags,manual_pose=c.manual_pose,at=c.now}
    c.spin_direction=if active then (if bit32.band(held,1)~=0 then 1 else 0)
        -(if bit32.band(held,2)~=0 then 1 else 0) else 0
    local releasing=not active and self.held_triggers~=0
    c.branch_ready=(phase=="manual" or phase=="hold") and not releasing
    return c,{branch_ready=c.branch_ready,
        reserve_controls=bit32.lshift(self.held_triggers,16),releasing=releasing}
end
-- Contextual rotation has exclusive ownership of qualifying original edges.
-- Held masks select continuous spin, but are never treated as fresh presses.
function Input:claim_triggers(context,phase,prefix,reserved)
    local active=phase~="manual" and phase~="direct_exit"
    for _,control in {16,17} do
        for _=1,100 do
            local row=self.read(control,{after=self.triggers[control]})
            if not row then break end
            if row.lost or row.control~=control or not later(row.sequence,self.triggers[control]) then
                return false,"original rotation input history was lost"
            end
            if later(row.sequence,prefix.tail) then break end
            self.triggers[control]=row.sequence
            if not row.claimed and (active or bit32.band(reserved or 0,bit32.lshift(1,control))~=0)
                and qualified(row,context) then
                local claimed=self.read(control,row.sequence)
                if not claimed or not claimed.claimed or claimed.sequence~=row.sequence
                    or not qualified(claimed,context) then
                    return false,"original rotation input ownership changed"
                end
            end
        end
        if later(prefix.tail,self.triggers[control]) then self.triggers[control]=prefix.tail end
    end
    return true
end
function Input:poll(context,phase,cutoff)
    if self.fault then return nil,self.fault end
    local function fail(why) self:cancel();self.fault=why;return nil,why end
    local a,b=self.read(14),self.read(15)
    if not a or not b then return fail("original balance input ownership was lost") end
    local through=if later(a.tail,b.tail) then b.tail else a.tail
    if cutoff and later(through,cutoff) then through=cutoff end
    local rows={}
    for _,control in {14,15} do
        for _=1,100 do
            local row=self.read(control,{after=self.cursors[control]})
            if not row then break end
            if row.lost then return fail("original balance input history was lost") end
            if later(row.sequence,through) then break end
            if row.control~=control or not later(row.sequence,self.cursors[control]) then
                return fail("original balance input cursor changed")
            end
            self.cursors[control]=row.sequence
            table.insert(rows,row)
        end
        -- The common prefix includes unrelated controls already inspected by
        -- this poll. An idle channel must not age out behind ordinary steering.
        if later(through,self.cursors[control]) then self.cursors[control]=through end
    end
    table.sort(rows,function(left,right) return later(right.sequence,left.sequence) end)
    local n=context.native
    local ready=Policy.supported(context) and context.playback_available and context.branch_ready~=false
        and (phase=="manual" or phase=="hold")
    if not ready then
        self.first=nil;self.owner=nil;self.episode=nil;self.phase=nil
        -- A normal animation phase boundary retires branch prefixes while
        -- preserving already owned rotation triggers until physical release.
        return nil
    end
    if self.owner~=n.owner_episode or self.episode~=context.manual_episode or self.phase~=phase then
        self.first=nil
        self.owner,self.episode,self.phase=n.owner_episode,context.manual_episode,phase
    end
    if self.first and not qualified(self.first,context) then self.first=nil end
    local chosen
    for _,row in rows do
        if row.claimed or not qualified(row,context) then self.first=nil;continue end
        if chosen then continue end -- Retire remaining rows rather than replaying a later branch.
        local first=self.first
        local window=if row.control==14 then 200 else 300
        local pair=first and row.at>=first.at and row.at-first.at<=window
            and same(first.origin,row.origin)
        if pair and (row.control==15 or (row.control==14 and phase=="hold")) then
            -- The SDK revalidates both exact original presses. A refused
            -- second claim cannot produce a partial gameplay action.
            self.first=nil
            local claimed_first=self.read(14,first.sequence)
            if not claimed_first or not claimed_first.claimed or claimed_first.sequence~=first.sequence
                or not qualified(claimed_first,context) then continue end
            local claimed_last=self.read(row.control,row.sequence)
            if not claimed_last or not claimed_last.claimed or claimed_last.sequence~=row.sequence
                or not qualified(claimed_last,context) then continue end
            chosen={action=if phase=="manual" then "balance_branch_one"
                    elseif row.control==14 then "balance_variant" else "balance_return",
                variant=if phase=="manual" then 2 elseif row.control==14 then 42 else 0,
                context="balance",balance_origin=if phase=="manual" then 0 else 2,
                owner_episode=n.owner_episode,contact_revision=n.contact_revision,
                action_revision=n.action_revision,first_sequence=first.sequence,
                sequence=row.sequence,at=row.at}
        elseif row.control==14 then self.first=row
        else self.first=nil end
    end
    return chosen
end
return Input
