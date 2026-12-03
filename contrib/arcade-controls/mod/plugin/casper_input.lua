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
    return setmetatable({read=read,cursors={[14]=cursor,[15]=cursor}},Input)
end
function Input:cancel()
    self.first=nil;self.owner=nil;self.episode=nil;self.phase=nil
    -- Subscription positions survive cancellation: held or previously seen
    -- buttons cannot become a fresh branch after a new balance episode.
end
function Input:poll(context,phase)
    if self.fault then return nil,self.fault end
    local function fail(why) self:cancel();self.fault=why;return nil,why end
    local a,b=self.read(14),self.read(15)
    if not a or not b then return fail("original balance input ownership was lost") end
    local through=if later(a.tail,b.tail) then b.tail else a.tail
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
    end
    table.sort(rows,function(left,right) return later(right.sequence,left.sequence) end)
    local n=context.native
    local ready=Policy.supported(context) and context.playback_available
        and (phase=="manual" or phase=="hold")
    if not ready then self:cancel();return nil end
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
