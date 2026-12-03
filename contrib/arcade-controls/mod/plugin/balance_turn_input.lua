-- Contextual Pivot policy. The existing SDK actuator independently checks
-- the original input and genuine supported balance before any native output.
local Input={}
Input.__index=Input
local function later(a,b) return #a>#b or (#a==#b and a>b) end
function Input.new(read,turn,cursor)
    assert(type(read)=="function" and type(turn)=="function" and type(cursor)=="string")
    return setmetatable({read=read,turn=turn,cursor=cursor},Input)
end
function Input:poll(status,prefix)
    if self.fault then return false,self.fault end
    if not prefix or prefix.lost then
        self.fault="original turn history is unavailable";return false,self.fault
    end
    if prefix.capture and not prefix.capture.known then return true end
    local balance=status.balance
    for _=1,100 do
        local row=self.read(17,{after=self.cursor})
        if not row then break end
        if row.lost or row.sequence=="0" or not later(row.sequence,self.cursor) then
            self.fault="original turn history was lost";return false,self.fault
        end
        if later(row.sequence,prefix.tail) then break end
        self.cursor=row.sequence
        local origin,current=row.origin,row.current
        if row.claimed or not balance or not balance.holding or not balance.supported
            or balance.episode=="0" or row.balance_episode~=balance.episode
            or not origin.valid or not current.valid or origin.airborne or current.airborne
            or origin.rail_family or current.rail_family or origin.state~=100 or current.state~=100
            or origin.mode~=1 or current.mode~=1 or origin.contacts~=current.contacts
            or origin.owner_episode~=current.owner_episode
            or origin.contact_revision~=current.contact_revision
            or origin.action_revision~=current.action_revision
            or origin.request_flags~=current.request_flags
            or row.at>row.observed_at or row.observed_at>=row.at+150 then continue end
        local direction=row.direction
        if direction~=0 and direction~=1 and direction~=2 and direction~=3 and direction~=4
            and direction~=6 and direction~=7 and direction~=8 and direction~=9 then
            self.fault="original turn direction is unavailable";return false,self.fault
        end
        local accepted,why=self.turn({control=17,sequence=row.sequence,valid_until=row.at+150,
            balance_episode=row.balance_episode,side=if direction==1 or direction==4 or direction==7
                then "backside" else "frontside"})
        -- A fresh native observation can refuse the old proposal. Retire the
        -- original edge exactly once, without retrying or stopping ordinary riding.
        self.last_refusal=if accepted then nil else why
    end
    if later(prefix.tail,self.cursor) then self.cursor=prefix.tail end
    return true
end
return Input
