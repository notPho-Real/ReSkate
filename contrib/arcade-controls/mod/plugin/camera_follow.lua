-- Follow policy uses the existing native camera's measured framing. Heading
-- follows travel, including native 180/Revert direction changes; it never turns
-- the skater or redirects board momentum.
local Follow={}
Follow.__index=Follow
local function finite(x) return type(x)=="number" and x==x and math.abs(x)<math.huge end
local function wrapped(x)
    return (x+math.pi)%(2*math.pi)-math.pi
end
function Follow.new()
    return setmetatable({last=nil,yaw=0,target=0,sample_seconds=0},Follow)
end
function Follow:reset(position,x,z)
    self.last=table.clone(position)
    local length=math.sqrt(x*x+z*z)
    self.yaw=if finite(length) and length>.01 then math.atan2(x,z) else 0
    self.target,self.sample_seconds=self.yaw,0
end
function Follow:heading(position,seconds)
    if not finite(seconds) or seconds<0 then return math.sin(self.yaw),math.cos(self.yaw) end
    for i=1,3 do if not finite(position[i]) then return math.sin(self.yaw),math.cos(self.yaw) end end
    local dt=math.min(seconds,.1)
    self.sample_seconds+=dt
    local dx,dz=position[1]-self.last[1],position[3]-self.last[3]
    local distance=math.sqrt(dx*dx+dz*dz)
    if distance>.0001 and self.sample_seconds>0 then
        local speed=distance/self.sample_seconds
        if speed>1 and speed<60 then self.target=math.atan2(dx,dz) end
        self.last=table.clone(position);self.sample_seconds=0
    elseif self.sample_seconds>=.1 then
        self.last=table.clone(position);self.sample_seconds=0
    end
    local angle=wrapped(self.target-self.yaw)
    if math.abs(math.abs(angle)-math.pi)<.00001 then angle=math.pi end
    self.yaw=wrapped(self.yaw+angle*(1-math.exp(-dt/.2)))
    return math.sin(self.yaw),math.cos(self.yaw)
end
function Follow:update(root,profile,seconds,restart)
    if type(root)~="table" or type(root.rotation)~="table" or type(profile)~="table" then return nil end
    local position,rotation=root.position,root.rotation
    if typeof(position)~="vector" then return nil end
    for _,value in {position.x,position.y,position.z,rotation[1],rotation[2],rotation[3],rotation[4],
        profile.distance,profile.height,profile.pitch,profile.fov,seconds} do
        if not finite(value) then return nil end
    end
    if not finite(rotation[1]) or not finite(rotation[2]) or not finite(rotation[3]) or not finite(rotation[4])
        or not finite(profile.distance) or not finite(profile.height) or not finite(profile.pitch)
        or not finite(profile.fov) or not finite(seconds) or seconds<0 then return nil end
    if profile.distance<.5 or profile.distance>15 or profile.fov<10 or profile.fov>150 then return nil end
    local target={position.x,position.y,position.z}
    if restart or not self.last then
        -- The back row of the same root quaternion used by native follow.
        local norm=rotation[1]^2+rotation[2]^2+rotation[3]^2+rotation[4]^2
        if norm<=.000001 then return nil end
        local x=2*(rotation[1]*rotation[3]+rotation[2]*rotation[4])/norm
        local z=1-2*(rotation[1]*rotation[1]+rotation[2]*rotation[2])/norm
        local length=math.sqrt(x*x+z*z)
        if length>.01 then x,z=x/length,z/length else x,z=0,1 end
        self:reset(target,x,z)
    end
    local hx,hz=self:heading(target,seconds)
    local cp,sp=math.cos(profile.pitch),math.sin(profile.pitch)
    local bx,by,bz=-hx*cp,-sp,-hz*cp
    local rx,rz=bz,-bx
    local flat=math.sqrt(rx*rx+rz*rz)
    if flat>.001 then rx,rz=rx/flat,rz/flat else rx,rz=1,0 end
    local ux,uy,uz=by*rz,bz*rx-bx*rz,-by*rx
    return {rx,0,rz,0,ux,uy,uz,0,bx,by,bz,0,
        target[1]-hx*profile.distance,target[2]+profile.height,target[3]-hz*profile.distance,1},target
end
return Follow
