-- Use the existing native stationary plant clip, selected from observed
-- animation mirroring. The SDK binds its contact to the actual physical hold.
-- No clip, requested pose or input receipt is physical acceptance evidence.
local Pose={}
Pose.__index=Pose
local name="animation/dingo/c_proto_onb_grab_bs_1ft_judo_footplant_loop"
local original="game:"..name
function Pose.new(animation,read_frame)
    for _,key in {"game_clips","info","mirror","prepare_controlled","begin_contact","end_contact","forget"} do
        assert(type(animation[key])=="function","native contact animation services are required")
    end
    assert(type(read_frame)=="function","native animation stance observation is required")
    return setmetatable({animation=animation,read_frame=read_frame},Pose)
end
function Pose:prepare()
    self.animation.prepare_controlled() -- also warms the pre-override pose read
    if self.ready then return true end
    local names,why=self.animation.game_clips("c_proto_onb_grab_bs_1ft_judo_footplant_loop")
    if not names then self.pending=why;return false end
    assert(table.find(names,name),"the native stationary plant clip is unavailable")
    local info=self.animation.info(original)
    assert(info and info.duration>0,"the native stationary plant clip is empty")
    local mirrored,reason=self.animation.mirror(original)
    assert(mirrored,reason or "native plant mirroring is unavailable")
    self.mirrored=mirrored;self.ready=true;self.pending=nil
    return true
end
function Pose:observe(receipt)
    if self.ticket and (receipt.sequence~=self.sequence or receipt.phase=="cancelled") then
        self.animation.end_contact(self.ticket);self.ticket=nil
    end
    if receipt.phase~="holding" or self.attempted==receipt.sequence or not self.ready then return end
    local frame=self.read_frame()
    if not frame then return end
    local clip=if frame.mirrored then self.mirrored else original
    local ticket,why=self.animation.begin_contact(clip,{sequence=receipt.sequence,
        support="Ground",joints={343,10},level=true,mirrored=frame.mirrored,blend=.04})
    -- The physical hold turns the body toward the wall over several steps.
    -- As in the native player, spend the animation attempt only on acquisition
    -- or a permanent refusal. The SDK rechecks the original hold and deadline
    -- on every call; a reach retry cannot extend or recreate physical support.
    local transient=why=="authored contact sample cannot reach the surface" or
        why=="authored contact pose cannot retain board support" or
        why=="native contact pose is invalid"
    if ticket or not transient then
        self.attempted=receipt.sequence
    end
    self.ticket=ticket;self.sequence=receipt.sequence;self.last_refusal=why
end
function Pose:stop()
    if self.ticket then self.animation.end_contact(self.ticket);self.ticket=nil end
    if self.mirrored then self.animation.forget(self.mirrored);self.mirrored=nil end
    self.ready=false
end
return Pose
