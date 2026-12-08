-- Fresh airborne A selects the existing physical plant/rebound transaction.
-- Original journal claims, native geometry and the sole anchored driver retain
-- ownership. A submission receipt is not evidence of a rebound or native score.
local Policy=require("wallplant_policy")
local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function successor(value)
    local digits=string.split(value,"")
    for i=#digits,1,-1 do
        local n=tonumber(digits[i])+1
        digits[i]=tostring(n%10)
        if n<10 then return table.concat(digits) end
    end
    return "1"..table.concat(digits)
end
local function action_continues(a,b)
    if a.action_revision==b.action_revision then return true end
    -- Original owner incident: the Ollie selection cleared between A capture
    -- and polling. It is still the same flight, not another gameplay command.
    -- Permit exactly that one revision, never arbitrary changed action state.
    return a.flip_known and a.flip_id==1 and b.flip_known and b.flip_id==-1
        and a.selection_revision and a.selection_revision~="0"
        and a.selection_revision==b.selection_revision
        and a.mode==b.mode and a.request_flags==b.request_flags
        and successor(a.action_revision)==b.action_revision
end
local function same_flight(a,b)
    return a.valid and b.valid and a.owner_episode==b.owner_episode
        and a.contact_revision==b.contact_revision and action_continues(a,b)
        and a.airborne_episode==b.airborne_episode and a.air_departure==b.air_departure
end
local function eligible(row)
    local a,b=row.origin,row.current
    return not row.claimed and a and b and same_flight(a,b)
        and a.airborne and b.airborne and not a.rail_family and not b.rail_family
        and a.state==201 and b.state==201 and b.mode<=2 and b.contacts==0
        and b.flip_known and b.flip_id==-1 and b.airborne_started_known
        and b.airborne_episode~="0" and a.owner_episode~="0"
        and row.at>=b.airborne_started_at and row.at>=a.sampled_at
        and row.at-a.sampled_at<=150 and row.observed_at>=row.at and row.observed_at<row.at+150
        and row.capture and row.capture.known and row.balance_episode=="0"
end
function Input.new(read,motion,cursor,binding,pose,diagnostic)
    assert(type(read)=="function" and type(motion)=="function" and type(cursor)=="string"
        and binding and type(binding.session)=="string" and type(binding.epoch)=="string",
        "owned native contact motion is required")
    return setmetatable({read=read,motion=motion,cursor=cursor,
        binding={session=binding.session,epoch=binding.epoch},pose=pose,diagnostic=diagnostic},Input)
end
function Input:stop()
    local pose_ok,pose_why=true,nil
    if self.pose then pose_ok,pose_why=pcall(self.pose.stop,self.pose) end
    local receipt,why=self.motion(nil)
    if not receipt then error(why or "native contact release refused") end
    self.pending=nil
    if not pose_ok then error(pose_why) end
end
function Input:observe(rows)
    if self.pending then
        local receipt,why=self.motion({operation="poll",sequence=self.pending.sequence})
        if self.diagnostic then self.diagnostic:record("wallplant_receipt",{receipt=receipt,reason=why,pose_refusal=self.pose and self.pose.last_refusal}) end
        if not receipt then
            -- A newer contextual command can retire this request. Cancel only
            -- this contact operation; the SDK preserves the newer request.
            self.last_refusal=why;self:stop()
        elseif receipt.sequence~=self.pending.sequence then
            return false,"native contact receipt changed"
        else
            if self.pose then self.pose:observe(receipt) end
            if receipt.phase=="holding" or receipt.phase=="released" then
                if not self.used or self.used.sequence~=receipt.sequence then
                    self.used=receipt;self.separated=false
                end
            end
            if receipt.status=="refused" or receipt.phase=="cancelled" or receipt.phase=="released" then
                self.last_receipt=receipt;self.pending=nil
            end
        end
    end
    for _,row in rows do
        local n=row.context
        if self.used and n.owner_episode~=self.used.frame.owner_episode then
            self.used=nil;self.separated=false
        end
        -- A verified riding return ends the previous jump's repeat latch.
        -- Ground wheel contacts need not produce an empty collision list.
        -- Missing reads and a pending physical hold cannot reset this gate.
        if self.used and not self.pending and n.valid and not n.airborne
            and not n.rail_family and n.state==100 and n.contacts==0xc000
            and row.at>self.used.started_at and later(n.step,self.used.frame.step) then
            if self.diagnostic then self.diagnostic:record("wallplant_repeat_reset",{reason="supported ground return",context=n}) end
            self.used=nil;self.separated=false
        end
        local used=self.used
        if used and row.at>used.started_at and later(n.step,used.frame.step) then
            local contacts,motion=row.contacts,row.motion
            -- Require an actual subsequent contact publication and measured
            -- outward displacement. Missing contact observations never prove
            -- separation. The native query still refuses outward approaches.
            if contacts and contacts.known and contacts.sampled_at>=used.started_at
                and #contacts.records==0 and motion and motion.known and motion.root_known then
                local distance=0
                for axis=1,3 do distance+=(motion.root_position[axis]-used.anchor[axis])*used.normal[axis] end
                if distance>0 then self.separated=true end
            end
        end
    end
    return true
end
function Input:poll(rows,status,prefix)
    local ok,why=self:observe(rows)
    if not ok then return false,why end
    if not prefix or prefix.lost then return false,"original wallplant history is unavailable" end
    if prefix.capture and not prefix.capture.known then return true end
    for _=1,100 do
        local row=self.read(12,{after=self.cursor})
        if not row then break end
        if row.lost or row.sequence=="0" or not later(row.sequence,self.cursor) then
            return false,"original wallplant history was lost"
        end
        if later(row.sequence,prefix.tail) then break end
        self.cursor=row.sequence
        if self.diagnostic then self.diagnostic:record("wallplant_A",{row=row,eligible=eligible(row),pending=self.pending,
            used=self.used,separated=self.separated,balance=status.balance}) end
        if self.pending or not eligible(row) then continue end
        local balance=status.balance
        if balance and (balance.pending or balance.holding or balance.releasing) then continue end
        if self.used and row.current.owner_episode~=self.used.frame.owner_episode then
            self.used=nil;self.separated=false
        end
        if self.used and (not self.separated or row.observed_at<self.used.started_at+1000) then continue end
        -- Claim only a qualifying airborne edge, never the ground launch.
        local claimed=self.read(12,row.sequence)
        if not claimed or claimed.lost or not claimed.claimed or claimed.sequence~=row.sequence
            or claimed.at~=row.at then return false,"original wallplant input ownership was lost" end
        local recheck=table.clone(claimed);recheck.claimed=false
        if not eligible(recheck) then continue end
        local request=Policy.parameters()
        request.operation="submit";request.session=self.binding.session;request.epoch=self.binding.epoch
        request.sequence=claimed.sequence;request.step=claimed.current.step;request.control=12
        -- The source physics step usually predates the controller edge. Its
        -- maximum age is independent of the edge's lifetime; neither may renew
        -- the other. AC14's 12 ms offset otherwise requested a 162 ms snapshot.
        request.valid_until=math.min(claimed.at,claimed.current.sampled_at)+150
        request.cancel_controls=0x3e330
        local receipt,reason=self.motion(request)
        if receipt then
            if receipt.sequence~=claimed.sequence then return false,"native contact request changed" end
            if receipt.status=="pending" or receipt.status=="submitted" then self.pending={sequence=claimed.sequence} end
        end
        if self.diagnostic then self.diagnostic:record("wallplant_submit",{request=request,receipt=receipt,reason=reason}) end
        self.last_refusal=if receipt then nil else reason
    end
    if later(prefix.tail,self.cursor) then self.cursor=prefix.tail end
    return true
end
function Input:busy() return self.pending~=nil end
return Input
