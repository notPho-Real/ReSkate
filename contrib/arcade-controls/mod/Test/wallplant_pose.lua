local Pose=modules.wallplant_pose
for _,mirrored in {false,true} do
    local ready,forgotten,stopped=false,0,0
    local requests={}
    local name="animation/dingo/c_proto_onb_grab_bs_1ft_judo_footplant_loop"
    local api={
        prepare_controlled=function() return true end,
        game_clips=function() return if ready then {name} else nil end,
        info=function(clip) assert(clip=="game:"..name);return {duration=.5} end,
        mirror=function(clip) assert(clip=="game:"..name);return "clip:mirrored" end,
        begin_contact=function(clip,request)
            assert(clip==(if mirrored then "clip:mirrored" else "game:"..name))
            assert(request.mirrored==mirrored and request.support=="Ground"
                and request.joints[1]==343 and request.joints[2]==10 and request.level and request.blend==.04)
            table.insert(requests,request);return tostring(#requests+100)
        end,
        end_contact=function(ticket) assert(ticket=="101" or ticket=="102");stopped+=1 end,
        forget=function(clip) assert(clip=="clip:mirrored");forgotten+=1 end,
    }
    local pose=Pose.new(api,function() return {mirrored=mirrored} end)
    assert(not pose:prepare())
    pose:observe({sequence="1",phase="pending"});assert(#requests==0)
    ready=true;assert(pose:prepare())
    pose:observe({sequence="1",phase="holding"});assert(#requests==1)
    for _=1,20 do pose:observe({sequence="1",phase="holding"}) end
    assert(#requests==1 and stopped==0) -- no deadline renewal or duplicate animation
    pose:observe({sequence="1",phase="released"});assert(stopped==0) -- native timed blend-out
    pose:observe({sequence="2",phase="holding"});assert(stopped==1 and #requests==2)
    pose:stop();assert(stopped==2 and forgotten==1)
    pose:stop();assert(stopped==2 and forgotten==1)
    assert(pose:prepare())
    api.begin_contact=function() return nil,"physical hold expired" end
    pose:observe({sequence="3",phase="holding"})
    assert(not pose.ticket and pose.last_refusal=="physical hold expired")
    api.begin_contact=function() error("same input cannot renew an expired pose") end
    pose:observe({sequence="3",phase="holding"})
    local retry=0
    api.begin_contact=function(_,request)
        assert(request.sequence=="4")
        retry+=1
        if retry==1 then return nil,"authored contact sample cannot reach the surface" end
        return "102"
    end
    pose:observe({sequence="4",phase="holding"})
    assert(retry==1 and not pose.ticket and pose.attempted=="3")
    pose:observe({sequence="4",phase="holding"})
    assert(retry==2 and pose.ticket=="102" and pose.attempted=="4")
    for _=1,20 do pose:observe({sequence="4",phase="holding"}) end
    assert(retry==2) -- acquired pose is never renewed
    pose:observe({sequence="4",phase="cancelled"})
    assert(not pose.ticket)
    api.begin_contact=function()
        retry+=1;return nil,"authored contact sample cannot reach the surface"
    end
    pose:observe({sequence="5",phase="holding"});assert(retry==3)
    pose:observe({sequence="5",phase="released"})
    pose:observe({sequence="5",phase="cancelled"})
    assert(retry==3 and not pose.ticket) -- no retries after the physical hold
    api.begin_contact=function() retry+=1;return nil,"physical hold expired" end
    pose:observe({sequence="5",phase="holding"})
    pose:observe({sequence="5",phase="holding"})
    assert(retry==4 and pose.attempted=="5") -- SDK deadline still wins
    for index,reason in {"authored contact pose cannot retain board support","native contact pose is invalid"} do
        local calls=0
        api.begin_contact=function() calls+=1;return nil,reason end
        local sequence=tostring(10+index)
        pose:observe({sequence=sequence,phase="holding"})
        pose:observe({sequence=sequence,phase="holding"})
        assert(calls==2 and not pose.ticket)
        pose:observe({sequence=sequence,phase="released"})
        assert(calls==2) -- precise transient diagnostics preserve the original deadline
    end
    for index,reason in {"authored contact pose is invalid","authored contact support frame is invalid","contact surface target is invalid"} do
        local calls=0
        api.begin_contact=function() calls+=1;return nil,reason end
        local sequence=tostring(20+index)
        pose:observe({sequence=sequence,phase="holding"})
        pose:observe({sequence=sequence,phase="holding"})
        assert(calls==1 and pose.attempted==sequence)
    end
    api.forget=function() error("cache cleanup failed") end
    assert(not pcall(pose.stop,pose) and pose.mirrored=="clip:mirrored")
end
print("Native wallplant clip selection, mirroring, physical receipt and cleanup replay passed")
