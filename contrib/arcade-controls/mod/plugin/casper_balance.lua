-- Casper reuses the governing Manual balance model. These are gameplay
-- admission and drag-selection rules, not animation or physical support.
-- The native coordinator must independently authenticate the balance episode,
-- owned playback and original contact material before applying any request.
local Casper={}
local scratch=buffer.create(4)
local function f(x) buffer.writef32(scratch,0,x);return buffer.readf32(scratch,0) end
local function finite(x) return type(x)=="number" and x==x and math.abs(x)<math.huge end
function Casper.supported(context)
    local n=context.native
    return finite(context.balance) and context.enabled and context.manual_admitted
        and context.balance_active and not context.competing_owner and not context.ollie
        and context.manual_episode~="0" and n.valid and n.owner_episode~="0"
        and n.contact_revision~="0" and n.action_revision~="0" and n.step~="0"
        and context.now>=n.sampled_at and context.now-n.sampled_at<=150
        and n.state==100 and n.mode==1
        and ((context.manual_pose=="manual" and n.contacts==0x4000)
            or (context.manual_pose=="nose_manual" and n.contacts==0x8000))
        and bit32.band(n.request_flags,0x40)==0 and not n.airborne and not n.rail_family
end
-- Original same-step material evidence only. A ray, visual material, previous
-- contact, or missing material classification uses the existing ordinary value.
function Casper.friction(native,surface)
    local deceleration=6
    if surface and surface.verified_support_material and native.valid
        and surface.owner_episode==native.owner_episode
        and surface.contact_revision==native.contact_revision and surface.step==native.step then
        if surface.kind=="rough" then deceleration=8
        elseif surface.kind=="sealed" then deceleration=3
        elseif surface.kind=="slick" then deceleration=.75 end
    end
    -- Preserve the existing native resistance model's coefficient units.
    return f(deceleration/f(60*f(.0254)))
end
return Casper
