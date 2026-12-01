local capture={known=true,at=100,buttons=0,right_x=0,right_y=0}
local row={observed_at=100,capture=capture}
local status={enabled=true,session="11",physics_cursor={epoch="22"}}
local root={position=vector.create(0,2,0),rotation={0,0,0,1}}
local profile={distance=3.4,height=1.5,pitch=-.15,fov=60}
local sets,binds,releases=0,0,0
local accept_bind,accept_set=true,true
local last_eye,last_forward,last_up
local input={program_press=function(control) assert(control==0);return row end}
local camera={
    bind_input=function(session,epoch)
        assert(session==status.session and epoch==status.physics_cursor.epoch)
        binds+=1;return accept_bind
    end,
    framing=function() return profile end,
    input_anchor=function() return root end,
    set=function(eye,forward,up,fov)
        assert(fov==60);sets+=1;last_eye,last_forward,last_up=eye,forward,up
        return accept_set
    end,
    release=function() releases+=1 end,
}
local controller=CameraInput.new(input,camera)
controller:stop();assert(releases==0)
assert(controller:poll(status) and binds==1 and sets==1)
assert(math.abs(last_eye.z+3.4)<.00001 and last_eye.y==3.5)
for hzIndex,hz in {30,60,120} do
    controller:stop();row.observed_at=1000*hzIndex;capture.at=row.observed_at
    root.position=vector.create(0,2,0);capture.right_x=0
    assert(controller:poll(status))
    for i=1,hz do
        row.observed_at+=1000/hz;capture.at=row.observed_at
        root.position=vector.create(0,2,i*5/hz);capture.right_x=24000
        assert(controller:poll(status))
    end
    assert(math.abs(last_eye.x)>1,"original right stick drives orbit")
    for i=1,hz*3 do
        row.observed_at+=1000/hz;capture.at=row.observed_at
        root.position=vector.create(0,2,5+i*5/hz);capture.right_x=0
        assert(controller:poll(status))
    end
    assert(math.abs(last_eye.x)<.001,"neutral recenters with the preserved response")
    -- A native reverse in travel changes follow heading. No physical control,
    -- body pose, stance flag or board velocity is written by this policy.
    local z=root.position.z
    for i=1,hz*2 do
        row.observed_at+=1000/hz;capture.at=row.observed_at
        root.position=vector.create(0,2,z-i*5/hz)
        assert(controller:poll(status))
    end
    assert(last_eye.z>root.position.z+3,"native 180 follows the new travel direction")
end
local before=releases
status.physics_cursor.epoch="23"
assert(controller:poll(status) and releases==before+1,"replacement epoch resets the camera lease")
before=releases;row.observed_at=capture.at+151
assert(not controller:poll(status) and releases==before+1,"stale original input releases")
assert(not controller:poll(status) and releases==before+1,"release is idempotent")
row.observed_at=capture.at
accept_bind=false;local writes=sets
assert(not controller:poll(status) and sets==writes,"refused binding never writes a camera")
accept_bind=true;assert(controller:poll(status))
accept_set=false;before=releases
assert(not controller:poll(status) and releases==before+1,"failed native camera write retains release intent")
accept_set=true;assert(controller:poll(status))
before=releases;capture.buttons=0x10
assert(not controller:poll(status) and releases==before+1,"Start withdraws camera")
capture.buttons=0;assert(controller:poll(status))
before=releases;status.enabled=false
assert(not controller:poll(status) and releases==before+1,"OFF withdraws camera")
status.enabled=true;assert(controller:poll(status))
before=releases;root=nil
assert(not controller:poll(status) and releases==before+1,"missing local root withdraws camera")
root={position=vector.create(0,2,0),rotation={0,0,0,1}}
assert(controller:poll(status));before=releases;row.observed_at-=1;capture.at=row.observed_at
assert(not controller:poll(status) and releases==before+1,"clock reversal cannot retain a camera")
print("input-bound Lua camera lifecycle and native-direction fixtures passed")
