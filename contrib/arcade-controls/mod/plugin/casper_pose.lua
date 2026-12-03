-- Casper's existing authored targets and key selection. Rig composition,
-- analytic limb solving, clip baking and playback stay in the generic SDK.
-- This prepares presentation only; a separately admitted native Manual must
-- own physical support, drag and score continuity throughout the trick.
local Motion=require("casper_motion")
local Pose={}
local v=vector.create
local up=v(0,1,0)
local rad=0.01745329252
local function dot(a,b) return vector.dot(a,b) end
local function length(a) return vector.magnitude(a) end
local function unit(a,fallback) local n=length(a);return if n>1e-6 then a/n else fallback end
local function conjugate(q) return {-q[1],-q[2],-q[3],q[4]} end
local function mul(a,b)
    return {a[4]*b[1]+a[1]*b[4]+a[2]*b[3]-a[3]*b[2],
        a[4]*b[2]-a[1]*b[3]+a[2]*b[4]+a[3]*b[1],
        a[4]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[4],
        a[4]*b[4]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3]}
end
local function normal(q)
    local n=math.sqrt(q[1]^2+q[2]^2+q[3]^2+q[4]^2)
    assert(n>1e-6 and n<math.huge,"valid authored rotation")
    return {q[1]/n,q[2]/n,q[3]/n,q[4]/n}
end
local function rotate(q,p)
    local xyz=v(q[1],q[2],q[3])
    local t=vector.cross(xyz,p)*2
    return p+t*q[4]+vector.cross(xyz,t)
end
local function axis_angle(axis,radians)
    local s=math.sin(radians*.5);return {axis.x*s,axis.y*s,axis.z*s,math.cos(radians*.5)}
end
local function slerp(a,b,t)
    local d=a[1]*b[1]+a[2]*b[2]+a[3]*b[3]+a[4]*b[4]
    if d<0 then b={-b[1],-b[2],-b[3],-b[4]};d=-d end
    if d>.9995 then return normal({a[1]+(b[1]-a[1])*t,a[2]+(b[2]-a[2])*t,
        a[3]+(b[3]-a[3])*t,a[4]+(b[4]-a[4])*t}) end
    local theta=math.acos(math.clamp(d,-1,1));local inv=1/math.sin(theta)
    local x,y=math.sin((1-t)*theta)*inv,math.sin(t*theta)*inv
    return normal({a[1]*x+b[1]*y,a[2]*x+b[2]*y,a[3]*x+b[3]*y,a[4]*x+b[4]*y})
end
local function point(frame,p) return frame.position+rotate(frame.rotation,p*frame.scale_axes) end
local function unpoint(frame,p) return rotate(conjugate(frame.rotation),p-frame.position)/frame.scale_axes end
local function sign(x) return if x<0 then -1 else 1 end
local joints={7,8,9,10,11,42,44,45,47,48,49,103,276,277,278,341,342,343,344,375,"board"}
function Pose.build(animation,seed)
    local owned={}
    local function keep(handle) assert(handle,"pose authoring refused");owned[handle]=true;return handle end
    local function forget(handle) if owned[handle] then animation.forget(handle);owned[handle]=nil end end
    local function solve(source,ops) return keep(animation.solve(source,0,ops)) end
    local function bake(keys,options) return keep(animation.bake(keys,options)) end
    local function build()
        local base=animation.sample(seed,joints,0,"placement")
        local local_pose=animation.sample(seed,joints,0)
        local board=base.board
        assert(board and board.scale_axes,"native pose with complete board frame required")
        local left_front=unpoint(board,base[343].position).z>unpoint(board,base[10].position).z
        local front=if left_front then {341,342,343} else {8,9,10}
        local back=if left_front then {8,9,10} else {341,342,343}
        local front_foot,back_foot=base[front[3]],base[back[3]]
        local toe=unpoint(front_foot,base[front[3]+1].position)
        assert(length(toe)>=.05 and length(toe)<=.25,"native forefoot proportions required")
        local shape=assert(animation.board_shape(seed,0))
        local support=base[375].position.y
        local side=if left_front then 1 else -1
        local forward=rotate(board.rotation,v(0,0,1))
        local level=axis_angle(up,math.atan2(forward.x,forward.z))
        local function axis(p) return rotate(level,p) end
        local function make(k,balance)
            balance=balance or 0
            local basis=slerp(board.rotation,level,k.upper)
            -- Existing from_euler applies X, then Y, then Z in the local frame.
            local roll_pitch=mul(axis_angle(v(1,0,0),k.pitch*rad),axis_angle(v(0,0,1),side*k.roll*rad))
            local shown={rotation=normal(mul(basis,mul(axis_angle(up,side*k.yaw*rad),roll_pitch))),
                position=board.position+axis(v(0,k.lift+(unpoint(board,back_foot.position).y-.08)*k.contact,0)),
                scale_axes=board.scale_axes}
            local low=shown.position.y
            for _,p in ipairs(shape) do low=math.min(low,shown.position.y+rotate(shown.rotation,p).y) end
            shown.position+=v(0,(support-low)*k.contact,0)
            local stage=solve(seed,{
                {op="rotation",joint="board",rotation=shown.rotation},
                {op="move",joint="board",offset=shown.position-board.position},
                {op="move",joint=7,offset=axis(v(side*.035*balance,-k.hip_drop,k.hip_back+.09*balance))},
                {op="turn",joint=7,rotation=axis_angle(axis(v(1,0,0)),(-4*k.upper+8*balance)*rad)},
                {op="turn",joint=42,rotation=axis_angle(axis(v(1,0,0)),(7*k.upper-16*balance)*rad)},
                {op="turn",joint=44,rotation=axis_angle(axis(v(0,0,1)),side*(5*k.upper+18*balance)*rad)},
                {op="turn",joint=103,rotation=axis_angle(axis(v(1,0,0)),-5*k.upper*rad)},
            })
            local function foot_rotation(native,ankle)
                local level_foot=normal(mul(mul(level,conjugate(board.rotation)),native.rotation))
                return normal(mul(axis_angle(axis(v(1,0,0)),ankle*k.contact*rad),
                    slerp(native.rotation,level_foot,k.contact)))
            end
            local front_rotation=foot_rotation(front_foot,-6)
            local front_direction=rotate(front_rotation,toe)
            local board_direction=rotate(conjugate(shown.rotation),front_direction)
            local anchor=point(shown,v(-sign(board_direction.x)*.13,.045,.25))
            local supported=anchor-rotate(front_rotation,toe*front_foot.scale_axes)
            local front_outward=-sign(dot(front_direction,axis(v(1,0,0))))
            local front_target=front_foot.position+(supported-front_foot.position)*k.contact
                +axis(v(front_outward*k.front_side,k.front_lift,0))
            local back_outward=if unpoint(board,back_foot.position).x<0 then -1 else 1
            local back_target=back_foot.position+(point(shown,v(-side*.015,-.10,-.32))-back_foot.position)*k.contact
                +axis(v(back_outward*k.back_side,k.back_lift,0))
            local lowered=solve(stage,{{op="lower",joint=7,limit=.15*k.contact,
                targets={{chain=front,target=front_target},{chain=back,target=back_target}}}})
            forget(stage)
            local current=animation.sample(lowered,{45,47,276},0,"placement")
            local ops={}
            for _,leg in {{front,front_foot,front_target,-6},{back,back_foot,back_target,5}} do
                local chain,native,target,ankle=leg[1],leg[2],leg[3],leg[4]
                local middle=(base[chain[1]].position+native.position)*.5
                local pole=unit(base[chain[2]].position-middle,axis(v(side,0,0)))
                table.insert(ops,{op="reach",chain=chain,target=target,pole=pole,rotation=foot_rotation(native,ankle)})
            end
            for _,chain in {{47,48,49},{276,277,278}} do
                local native,shoulder=base[chain[3]],current[chain[1]]
                local across=shoulder.position-current[45].position
                local outward=unit(v(across.x,0,across.z),axis(v(1,0,0)))
                local response=(if chain[1]==47 then 1 else -1)*balance
                local balanced=shoulder.position+outward*(.35+.07*math.abs(balance))
                    +v(0,-.24+.12*response,0)+axis(v(0,0,-.04+.18*response))
                table.insert(ops,{op="reach",chain=chain,target=native.position+(balanced-native.position)*k.upper,
                    pole=v(0,-1,0)+axis(v(0,0,-.3)),rotation=native.rotation})
                table.insert(ops,{op="rotation",joint=chain[3],rotation=local_pose[chain[3]].rotation})
            end
            local result=solve(lowered,ops);forget(lowered)
            if k.contact==0 and k.front_lift==0 and k.back_lift==0 and k.front_side==0 and k.back_side==0
                and k.upper==0 and k.hip_drop==0 and k.hip_back==0 then
                forget(result)
                result=solve(seed,{{op="rotation",joint="board",rotation=shown.rotation},
                    {op="move",joint="board",offset=shown.position-board.position}})
            end
            return result
        end
        local entry,flip={},{}
        for _,k in Motion.entry do
            local pose=make(k)
            table.insert(entry,{clip=pose,time=k.time,weight=k.weight})
        end
        local direct=bake(entry,{reverse=true,fade_out={from=.2,to=.3}})
        entry[#entry].ease="linear";entry[#entry].hz=1
        for _,balance in {-1,-.5,0,.5,1} do
            local k=table.clone(Motion.hold[1]);k.time=2+balance;k.pitch+=2*balance
            table.insert(entry,{clip=make(k,balance),time=k.time,weight=1,ease="linear"})
        end
        entry[#entry].hz=1
        table.insert(entry,{clip=seed,time=15,weight=0})
        local held=bake(entry)
        for _,k in Motion.flip do table.insert(flip,{clip=make(k),time=k.time,weight=k.weight}) end
        local exit=bake(flip)
        local result={range={start=1,finish=3,idle_amplitude=.30,edge_amplitude=.45}}
        for name,handle in {entry=held,direct_exit=direct,flip_exit=exit} do
            local info=animation.info(handle);info.handle=handle;result[name]=info
        end
        -- Return only the complete clip set; every temporary pose follows the
        -- ordinary plugin cache lifetime even if any solver/baker refuses.
        for handle in owned do if handle~=held and handle~=direct and handle~=exit then forget(handle) end end
        owned={}
        return result
    end
    local ok,result=pcall(build)
    if not ok then
        for handle in owned do pcall(animation.forget,handle) end
        return nil,tostring(result)
    end
    return result
end
return Pose
