-- Run against a genuine eligible flight assembled by the retained-policy oracle.
-- The API here is a recording double, never native execution evidence.
return function(staged,observed,clone)
    local checks=0
    local function check(value,why) assert(value,why);checks+=1 end
    for _,action in {"level_out","spine","hip","acid_drop"} do
    for _,fault in {"none","refused","unavailable","ticket","sequence","owner","action","contact",
        "selection","deadline","future","velocity","late_air","late_landing"} do
        local driver=clone(staged)
        local controller=driver.controller
        local held=driver.clearance
        local source=held.source.native
        if action~="level_out" then
            held.plan.action=action;held.plan.landing={4,0,0};held.plan.normal={.8,.6,0}
            held.plan.destination={valid=true,samples={}}
            for i=1,9 do held.plan.destination.samples[i]={valid=true,point={4,0,0},normal={.8,.6,0}} end
            held.plan.crest={}
            for i=1,3 do held.plan.crest[i]={valid=true,point={2,1,0},normal={0,1,0}} end
            check(controller:stage(held.plan,held.source,source.sampled_at,held.gravity),"transfer stages without claiming native execution")
        end
        local operations,cancellations={},0
        driver.query=function(request)
            check(request==nil,"a submitted query is only cancelled, never recast")
            cancellations+=1;return {status="cancelled"}
        end
        local receipt={status="pending",ticket=held.ticket,sequence=held.sequence}
        driver.motion=function(request)
            table.insert(operations,clone(request))
            if request.operation=="submit" then
                check(request.ticket==held.ticket and request.velocity~=held.plan.velocity,
                    "submit copies the proposal and preserves the original clearance ticket")
                check(request.gravity==held.gravity and request.limits.elapsed==.05
                    and request.limits.cadence==.00001 and request.limits.velocity==.3
                    and request.limits.position==.25,"retained physical tolerances")
                if action~="level_out" then
                    check(request.alignment.radians_per_second==2.5 and request.alignment.milliseconds==2500
                        and request.alignment.normal~=held.plan.normal,"bounded copied destination alignment")
                else check(request.alignment==nil,"existing Level Out native adoption remains unchanged") end
                if fault=="unavailable" then return nil end
            end
            return clone(receipt)
        end
        local ok=driver:submit_flight()
        check(ok and #operations==1,"one submission attempt")
        if fault=="unavailable" then
            check(not driver.motion_pending and not driver.flight and cancellations==1,
                "unavailable native action retires request and clearance")
            check(controller.phase=="native_air","refusal preserves natural native flight")
            check(driver:submit_flight() and #operations==1,"unavailable input cannot replay")
            continue
        end
        check(controller.phase=="requested" and driver.motion_pending,
            "queue receipt is not native execution")
        check(driver:submit_flight() and #operations==1,"a pending input never resubmits")
        check(driver:poll_motion() and #operations==2 and controller.phase=="requested",
            "pending poll cannot manufacture native ownership")
        receipt.status=if fault=="refused" then "refused" else "submitted"
        receipt.at=source.sampled_at+1;receipt.frame=clone(source)
        receipt.velocity=clone(held.plan.velocity)
        if fault=="ticket" then receipt.ticket="999" end
        if fault=="sequence" then receipt.sequence="999" end
        if fault=="owner" then receipt.frame.owner_episode="999" end
        if fault=="action" then receipt.frame.action_revision="999" end
        if fault=="contact" then receipt.frame.contact_revision="999" end
        if fault=="selection" then receipt.frame.selection_revision="999" end
        if fault=="deadline" then receipt.at=held.deadline end
        if fault=="future" then receipt.at=source.sampled_at-1 end
        if fault=="velocity" then receipt.velocity[1]=0/0 end
        if fault=="late_air" or fault=="late_landing" then
            controller.previous.native.step=tostring(tonumber(source.step)+2)
            controller.previous.native.sampled_at=held.deadline+20
            controller.previous.velocity={7,-8,9}
            if fault=="late_landing" then
                controller.previous.native.airborne=false
                controller.previous.native.state=100;controller.previous.native.contacts=0x4000
                controller.phase="landed";controller.landing.contact={physical=true}
            end
        end
        local previous,landing=controller.previous,controller.landing.contact
        local before=clone(previous)
        ok=driver:poll_motion()
        local valid=fault=="none" or fault=="refused" or fault=="late_air" or fault=="late_landing"
        check(ok==valid,"only matching physical submission receipts are reconciled")
        check(controller.previous==previous and controller.landing.contact==landing
            and previous.native.step==before.native.step and previous.native.sampled_at==before.native.sampled_at
            and previous.velocity[1]==before.velocity[1] and previous.velocity[2]==before.velocity[2],
            "receipt never rewinds or overwrites original motion and landing observations")
        if valid then
            check(not driver.motion_pending and not driver.flight and cancellations==1,
                "terminal receipt retires the original queued command")
            local phase=if fault=="refused" then "native_air"
                elseif fault=="late_landing" then "landed" else "native_owned"
            check(controller.phase==phase,"native receipt preserves the appropriate current phase")
            check(driver:poll_motion() and #operations==3,"completed motion is not polled or executed again")
            if fault~="refused" then
                receipt.velocity[1]=999
                check(controller.native_submission.velocity[1]~=999,"immutable retained submission evidence")
            end
        else
            check(controller.phase=="requested" and not controller.native_submission,
                "bad receipt cannot create native execution evidence")
        end
    end
    end
    return checks
end
