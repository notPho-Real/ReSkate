-- Contextual trigger policy ported from the retained controller. It grants
-- neither a native turn nor flight authority; execution separately consumes
-- the exact original press under the SDK's ownership and support checks.
local Trigger={}
local function later(a,b) return #a>#b or (#a==#b and a>b) end
local function distance(a,b)
    if a==b then return 0 end
    if not later(a,b) then return math.huge end
    local result,place,borrow=0,1,0
    for i=1,#a do
        local x=tonumber(string.sub(a,-i,-i))
        local y=if i<=#b then tonumber(string.sub(b,-i,-i)) else 0
        local d=x-y-borrow
        if d<0 then d+=10;borrow=1 else borrow=0 end
        result+=d*place
        if result>100 then return math.huge end
        place*=10
    end
    return result
end
local function fresh(n,now)
    return n and n.valid and n.owner_episode~="0" and n.contact_revision~="0"
        and n.action_revision~="0" and n.step~="0" and now>=n.sampled_at and now-n.sampled_at<=150
end
local function riding(n)
    return (n.state==100 or n.state==103) and (n.contacts==0x4000 or n.contacts==0x8000 or n.contacts==0xc000)
end
function Trigger.qualify(controller,input,owner,prior_deadline)
    local now,n,current=input.observed_at,input.origin,input.current
    owner=owner or "none";prior_deadline=prior_deadline or 0
    if input.sequence=="0" or (input.control~=16 and input.control~=17) or input.lost
        or not fresh(n,input.at) or not fresh(current,now)
        or (input.balance_episode and input.balance_episode~="0") or n.rail_family
        or (not n.airborne and ((n.state~=100 and n.state~=103) or n.mode>1))
        or (owner~="none" and owner~="landing" and owner~="transfer") then return nil end
    local frame=controller.previous and controller.previous.native
    if not frame or not frame.valid or current.owner_episode~=frame.owner_episode or n.owner_episode~=frame.owner_episode
        or now<input.at or later(n.step,current.step) or current.sampled_at<n.sampled_at then return nil end
    local landing=controller.landing
    local takeoff=landing.takeoff and landing.takeoff.native
    if owner~="transfer" then
        local deadline=landing:deadline(n,input.at,frame,now)
        if deadline~=0 and current.airborne_episode==frame.airborne_episode
            and current.air_departure==frame.air_departure and current.airborne==frame.airborne then
            return {owner="landing",deadline=deadline,ready=landing:ready(frame,now)
                and not current.airborne and current.state==100 and current.mode<=1}
        end
        if landing:contact_publication_pending(current,now) and input.at>=takeoff.sampled_at and now-input.at<=180
            and n.airborne_episode==takeoff.airborne_episode
            and distance(n.air_departure,takeoff.air_departure)==(if n.airborne then 0 else 1) then
            return {owner="landing",deadline=input.at+430,ready=false}
        end
        local steps=distance(current.step,n.step)
        if owner=="landing" and not landing.contact and takeoff and takeoff.valid
            and not n.airborne and not current.airborne and not current.rail_family and riding(n) and riding(current)
            and current.state==n.state and current.mode==n.mode and current.mode<=1
            and n.flip_known and current.flip_known and n.flip_id==-1 and current.flip_id==-1
            and n.selection_revision~="0" and n.selection_revision==frame.selection_revision
            and current.selection_revision==n.selection_revision and current.request_flags==n.request_flags
            and current.mode_revision==n.mode_revision and current.action_revision==n.action_revision
            and distance(current.contact_revision,n.contact_revision)<=steps
            and n.airborne_episode==takeoff.airborne_episode and distance(n.air_departure,takeoff.air_departure)==1
            and current.airborne_episode==n.airborne_episode and current.air_departure==n.air_departure
            and now>=n.sampled_at and now-n.sampled_at<=100 and now<=prior_deadline
            and controller.previous.seconds and controller.previous.seconds>=.001 and controller.previous.seconds<=.1 and steps*controller.previous.seconds<=.100001 then
            return {owner="landing",deadline=math.min(prior_deadline,n.sampled_at+100),ready=false}
        end
    end
    if owner=="landing" or not n.airborne or not current.airborne or not controller:eligible(frame,now)
        or n.airborne_episode~=current.airborne_episode or n.air_departure~=current.air_departure
        or n.airborne_episode~=frame.airborne_episode or n.air_departure~=frame.air_departure
        or not takeoff or later(takeoff.step,n.step) or input.at<takeoff.sampled_at or now-input.at>150 then return nil end
    return {owner="transfer",deadline=input.at+150,ready=true}
end
return Trigger
