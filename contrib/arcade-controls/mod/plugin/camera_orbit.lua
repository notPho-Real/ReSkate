-- Orbit/recenter policy for a supplied native follow frame. The eye and all
-- basis axes receive the same rigid transform; the board and skater are untouched.
local Orbit={}
Orbit.__index=Orbit
local function finite(value)
    return type(value)=="number" and value==value and math.abs(value)<math.huge
end
local function axis(value)
    if math.abs(value)<=.2 then return 0 end
    return math.sign(value)*(math.min(math.abs(value),1)-.2)/.8
end
function Orbit.new()
    return setmetatable({yaw=0,pitch=0},Orbit)
end
function Orbit:reset()
    self.yaw,self.pitch=0,0
end
function Orbit:update(follow,target,right_x,right_y,seconds)
    if type(follow)~="table" or type(target)~="table" then return nil end
    for i=1,16 do if not finite(follow[i]) then return nil end end
    for i=1,3 do if not finite(target[i]) then return nil end end
    if not finite(right_x) or not finite(right_y) or not finite(seconds) or seconds<0 then return nil end
    local dt=math.min(seconds,.05)
    local blend=1-math.exp(math.log(15/16)*dt*60)
    local horizontal,vertical=axis(right_x),axis(right_y)
    self.yaw+=(-horizontal*3-self.yaw)*blend
    self.pitch+=(-vertical*(if vertical>0 then 1.4 else .56)-self.pitch)*blend
    local dx,dy,dz=follow[13]-target[1],follow[14]-target[2],follow[15]-target[3]
    local radius=math.sqrt(dx*dx+dy*dy+dz*dz)
    if not finite(radius) or radius<.5 or radius>15 then return nil end
    if self.yaw==0 and self.pitch==0 then return table.clone(follow) end
    local base_pitch=math.asin(math.clamp(dy/radius,-1,1))
    local pitch=math.clamp(base_pitch+self.pitch,math.min(-.35,base_pitch),math.max(1.25,base_pitch))
    local elevation=pitch-base_pitch
    local yaw=math.atan2(dx,dz)+self.yaw
    local sy,cy=math.sin(yaw),math.cos(yaw)
    local turn_sin,turn_cos=math.sin(self.yaw),math.cos(self.yaw)
    local tilt_sin,tilt_cos=math.sin(elevation),math.cos(elevation)
    local function rotate(x,y,z)
        local turned_x=x*turn_cos+z*turn_sin
        local turned_z=z*turn_cos-x*turn_sin
        local side=turned_x*cy-turned_z*sy
        local radial=turned_x*sy+turned_z*cy
        local tilted=radial*tilt_cos-y*tilt_sin
        return side*cy+tilted*sy,radial*tilt_sin+y*tilt_cos,tilted*cy-side*sy
    end
    local result=table.clone(follow)
    for i=1,9,4 do
        result[i],result[i+1],result[i+2]=rotate(follow[i],follow[i+1],follow[i+2])
    end
    local x,y,z=rotate(dx,dy,dz)
    result[13],result[14],result[15]=target[1]+x,target[2]+y,target[3]+z
    return result
end
return Orbit
