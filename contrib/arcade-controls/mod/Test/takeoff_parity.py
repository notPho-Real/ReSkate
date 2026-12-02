"""Compare Lua correlated takeoff recognition with the accepted native policy."""
import argparse,subprocess
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument("--reference",type=Path,required=True)
parser.add_argument("--luau-runner",type=Path,required=True)
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
args.output.mkdir(parents=True,exist_ok=True)
reference=subprocess.run([str(args.reference)],text=True,capture_output=True,check=True).stdout
(args.output/"takeoff-reference.luau").write_text(reference)
source="local Landing=(function()\n"+(root/"plugin/vert_landing.lua").read_text()+"\nend)()\nlocal function require(name) assert(name==\"vert_landing\");return Landing end\n"+"local Takeoff=(function()\n"+(root/"plugin/vert_takeoff.lua").read_text()+"\nend)()\n"
source+="local Flight=(function()\n"+(root/"plugin/vert_flight.lua").read_text()+"\nend)()\n"
source+="local Trigger=(function()\n"+(root/"plugin/vert_trigger.lua").read_text()+"\nend)()\n"
source+="local Ramp=(function()\n"+(root/"plugin/ramp_support.lua").read_text()+"\nend)()\n"
source+="local function require(name) return ({vert_takeoff=Takeoff,ramp_support=Ramp,vert_trigger=Trigger,vert_flight=Flight})[name] end\n"
source+="local VertInput=(function()\n"+(root/"plugin/vert_input.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="local test_motion=(function()\n"+(root/"Test/air_motion.lua").read_text()+"\nend)()\n"
source+="""
local checks=0
local adapter_cases={}
local flight_adapter_tested=false
local function clone(value)
    if type(value)~="table" then return value end
    local result={}
    for key,item in value do result[key]=clone(item) end
    return setmetatable(result,getmetatable(value))
end
for case,scenario in cases do

    if scenario.kind=="alignment" then
        local actual=Flight.align(scenario.target,scenario.normal,scenario.seconds)
        assert((actual~=nil)==scenario.admitted,"alignment admission "..case);checks+=1
        if actual then
            for i=1,16 do
                assert(math.abs(actual[i]-scenario.expected[i])<.000002,"alignment pose "..case);checks+=1
            end
            for _,i in {4,8,12,13,14,15,16} do
                assert(actual[i]==scenario.target[i],"alignment preserves carrier translation");checks+=1
            end
            assert(actual~=scenario.target,"alignment cannot mutate the input target");checks+=1
        end
        continue
    end

    if scenario.kind=="level_out" then
        local actual=Flight.level_out(scenario.velocity,scenario.direction)
        assert((actual~=nil)==scenario.admitted,"Level Out admission "..case);checks+=1
        if actual then
            assert(actual.action=="level_out" and not actual.clear and not scenario.clear,
                "a velocity proposal cannot claim clearance or native execution");checks+=1
            local before,after,delta=0,0,0
            for i=1,3 do
                assert(math.abs(actual.velocity[i]-scenario.expected[i])<=.00001,"Level Out velocity "..case)
                assert(math.abs(actual.direction[i]-scenario.selected[i])<=.000001,"Level Out direction "..case)
                before+=scenario.velocity[i]^2;after+=actual.velocity[i]^2
                delta+=(actual.velocity[i]-scenario.velocity[i])^2;checks+=2
            end
            local speed=math.sqrt(before)
            assert(math.sqrt(after)<=speed+.00002,"Level Out cannot add kinetic energy")
            assert(math.sqrt(delta)<=math.min(8,speed*.65)+.00002,"Level Out impulse budget")
            assert(actual.velocity[2]*scenario.velocity[2]>=0 and
                math.abs(actual.velocity[2])<=math.abs(scenario.velocity[2])+.00001,
                "descending Level Out cannot relaunch");checks+=3
            assert(actual.velocity~=scenario.velocity and actual.direction~=scenario.direction,"copied proposal");checks+=1
        end
        continue
    end
    local controller=Takeoff.new()
    local last,released
    for index,event in scenario.events do

        if event.flight_op then
            local n=last.native
            local accepted=false
            if event.flight_op=="request" then
                accepted=controller:request(n,event.now,event.edge,event.sequence,event.intent)
            elseif event.flight_op=="unavailable" then
                controller:unavailable(event.now,n.owner_episode,true,false)
            elseif event.flight_op=="stage" then
                local proposal=Flight.level_out(last.velocity,controller:direction())
                proposal.clear=event.clear
                local query=clone(last);query.native.flip_known=event.flip_known;query.native.flip_id=event.flip_id
                query.velocity=event.velocity
                accepted=controller:stage(proposal,query,event.now,event.gravity)
            elseif event.flight_op=="consume" then
                local reason
                released,reason=controller:consume(n,last.seconds,event.now,last.velocity)
                accepted=released~=nil
                assert(reason==event.reason,"plan rejection "..case.." / "..index..": "..tostring(reason));checks+=1
                if released then
                    for i=1,3 do assert(math.abs(released.velocity[i]-event.velocity[i])<.00001,"carried native velocity delta");checks+=1 end
                end
            elseif event.flight_op=="submit" then
                local submit=clone(n);local plan=clone(released);local fault=event.fault
                for code,key in {[22]="action_revision",[23]="contact_revision",[24]="mode_revision",[25]="selection_revision"} do
                    if fault==code then submit[key]=tostring(tonumber(submit[key])+1) end
                end
                if fault==26 then submit.request_flags=bit32.bxor(submit.request_flags,0x20) end
                if fault==27 then submit.state=200 end
                if fault==28 then plan.velocity[1]+=0.01 end
                if fault==29 then plan.clear=false end
                accepted=controller:submitted_native_level_out(submit,event.now,plan)
            end
            assert(event.accepted==nil or accepted==event.accepted,"flight transaction admission "..case.." / "..index);checks+=1
            assert(controller.phase==event.phase,"flight transaction phase "..case.." / "..index);checks+=1
            continue
        end
        for key,value in event.value.extra do event.value.native[key]=value end
        last=clone(event.value)
        local actual
        if event.publication then
            local publication={at=event.at,mismatches=event.mismatches,live=event.live,observation=event.value}
            local retained
            if event.op==1 then retained=controller:publication_gap(publication)
            elseif event.op==2 then retained=controller:observe_landing_publication(publication)
            else retained=controller:observe_ramp_publication(publication) end
            assert(retained==event.retained,"publication result mismatch case "..case.." event "..index);checks+=1
            actual=controller.phase
        elseif event.op==3 then
            controller:unavailable(event.at,event.value.native.owner_episode,event.value.enabled,event.value.contested)
            actual=controller.phase
        else actual=controller:observe(event.value) end
        local label=" case "..case.." event "..index
        local direction=controller:direction()
        for i=1,3 do assert(math.abs(direction[i]-event.direction[i])<=.000001,"flight direction"..label);checks+=1 end
        assert(math.abs(controller:gravity()-event.gravity)<=.00001,"original gravity"..label);checks+=1
        direction[1]=999 -- Returned direction must not mutate retained policy.
        assert(actual==event.phase,"phase mismatch"..label..": "..actual.." / "..event.phase);checks+=1
        for i,age in {0,150,151,4000,4001} do
            local n=event.value.native
            assert(controller:eligible(n,n.sampled_at+age)==event.eligible[i],"eligibility mismatch"..label);checks+=1
        end
        local landing=controller.landing
        assert((landing.takeoff~=nil)==event.landing.takeoff,"landing takeoff"..label);checks+=1
        assert((landing.contact~=nil)==event.landing.contact,"landing contact"..label);checks+=1
        assert(landing:support_publication_at()==event.landing.support_at,"landing support"..label);checks+=1
        local n=event.value.native
        assert(landing:ready(n,n.sampled_at)==event.landing.ready,"landing ready"..label);checks+=1
        assert(landing:available(n,n.sampled_at)==event.landing.available,"landing available"..label);checks+=1
        for i,expected in event.triggers do
            local receipt={control=16+(i-1)%2,sequence="1",at=n.sampled_at,
                origin=n,current=n,observed_at=n.sampled_at+(if i>3 then 151 else 0),balance_episode="0"}
            local owner=({"none","landing","transfer"})[(i-1)%3+1]
            local decision=Trigger.qualify(controller,receipt,owner,n.sampled_at+430)
            assert((if decision then decision.owner else "none")==expected.owner,"trigger owner"..label.." index "..i);checks+=1
            assert((if decision then decision.deadline else 0)==expected.deadline,"trigger deadline"..label);checks+=1
            assert((if decision then decision.ready else false)==expected.ready,"trigger readiness"..label);checks+=1
            if i==1 and decision and decision.owner=="transfer" and not flight_adapter_tested then
                flight_adapter_tested=true
                for _,control in {16,17} do
                    for _,failure in {"none","missing","unclaimed","lost","sequence","control","time","landed","owner","expired"} do
                        local original=clone(receipt)
                        original.control=control;original.cursor="1";original.tail="1";original.claimed=false
                        original.capture={known=true,controls={direction=0}}
                        local live=clone(original)
                        local claims,turns=0,0
                        local reader=function(selected,after)
                            if selected==12 then return live end
                            if selected~=control then return nil end
                            if type(after)=="string" then
                                claims+=1
                                assert(after==original.sequence,"claim exact original flight sequence")
                                if failure=="missing" then return nil end
                                local result=clone(original);result.claimed=true
                                if failure=="unclaimed" then result.claimed=false
                                elseif failure=="lost" then result.lost=true
                                elseif failure=="sequence" then result.sequence="2"
                                elseif failure=="control" then result.control=12
                                elseif failure=="time" then result.at+=1
                                elseif failure=="landed" then result.current.airborne=false
                                elseif failure=="owner" then result.current.owner_episode="foreign"
                                elseif failure=="expired" then result.observed_at+=151 end
                                return result
                            end
                            if after and after.after~="0" then return nil end
                            return original
                        end
                        local driver=VertInput.new(reader,function() turns+=1;return true end,"0")
                        driver.controller=clone(controller)
                        local ok,why=driver:poll({})
                        local invalid=failure=="missing" or failure=="unclaimed" or failure=="lost"
                            or failure=="sequence" or failure=="control" or failure=="time"
                        assert(ok~=invalid and (not invalid or why=="original flight input ownership was lost"),
                            "flight claim refusal cannot fall through to setup: "..failure)
                        assert(claims==1 and turns==0,"flight uses only its exact journal claim")
                        checks+=3
                        if failure=="none" then
                            assert(driver.flight and driver.flight.control==control and driver.flight.sequence=="1"
                                and driver.flight.deadline==original.at+150
                                and driver.controller.phase=="requested","original bounded flight request")
                            assert(driver:poll({}) and claims==1 and turns==0,"held flight edge is not replayed")
                            live.observed_at=original.at+151
                            live.current.sampled_at=live.observed_at
                            assert(driver:poll({}) and not driver.flight and driver.controller.phase=="native_air"
                                and claims==1 and turns==0,"expiry preserves flight without renewing or executing")
                            checks+=3
                            for _,hz in {30,60,120} do
                            for _,fault in {"none","obstruction","partial","ticket","count","expired"} do
                                local observed=clone(original)
                                observed.current.state=201;observed.current.contacts=0
                                observed.current.flip_known=true;observed.current.flip_id=-1
                                local query_calls,cancels=0,0
                                local held_request
                                local query=function(request)
                                    if not request then cancels+=1;return {status="cancelled"} end
                                    query_calls+=1
                                    if request.operation=="begin" then
                                        held_request=clone(request)
                                        assert(request.session=="7" and request.epoch=="8"
                                            and request.sequence==original.sequence and request.control==control)
                                        assert(#request.rays==72 and request.valid_until==math.min(original.at+150,
                                            observed.current.sampled_at+50),"complete footprint and original deadlines")
                                        if fault=="obstruction" then return nil,"blocked" end
                                        return {status="pending",ticket="9",completed=64,count=72,native_casts=64,rays=64}
                                    end
                                    assert(request.ticket=="9" and held_request,"poll exact SDK transaction")
                                    return {status="clear",ticket=if fault=="ticket" then "10" else "9",
                                        completed=if fault=="partial" then 64 else 72,
                                        count=if fault=="count" then 71 else 72,native_casts=8,rays=8}
                                end
                                local staged=VertInput.new(reader,function() error("query cannot turn") end,"0",query,
                                    {session="7",epoch="8"})
                                staged.controller=clone(controller)
                                assert(staged.controller:request(observed.current,observed.observed_at,observed.at,observed.sequence))
                                staged.controller.previous={native=clone(observed.current),position={0,3,0},
                                    velocity={6,2,0},seconds=1/60}
                                staged.controller.travel_direction={1,0,0}
                                staged.flight={control=control,sequence=original.sequence,deadline=original.at+150}
                                assert(staged:query_flight(observed))
                                if fault=="obstruction" then
                                    assert(not staged.clearance and cancels==1 and staged.controller.phase=="requested")
                                    assert(staged:query_flight(observed) and query_calls==1,"no retry on unchanged native step")
                                else
                                    assert(staged.clearance and not staged.clearance.ready and not staged.controller.plan,
                                        "partial geometry cannot stage a flight plan")
                                    if fault=="expired" then observed.observed_at=held_request.valid_until
                                    else
                                        observed.observed_at+=math.floor(1000/hz)
                                        observed.current.sampled_at=observed.observed_at
                                        -- This representative fixture uses a small exact native step.
                                        observed.current.step=tostring(tonumber(observed.current.step)+1)
                                    end
                                    local ok=staged:query_flight(observed)
                                    local malformed=fault=="partial" or fault=="ticket" or fault=="count"
                                    assert(ok~=malformed,"malformed completion cannot become clearance")
                                    if fault=="none" then
                                        assert(staged.clearance.ready and staged.controller.plan.clear
                                            and staged.controller.phase=="requested","clearance stages but never submits native AIR")
                                        assert(staged:query_flight(observed) and query_calls==2,"completed query is not repeated")
                                        checks+=test_motion(staged,observed,clone)
                                    elseif fault=="expired" then
                                        assert(not staged.clearance and cancels==1 and query_calls==1,
                                            "expired geometry is cancelled without a new clock")
                                    end
                                end
                                checks+=6
                            end
                            end
                        elseif not invalid then
                            assert(not driver.flight and driver.controller.phase=="native_air",
                                "changed context consumes no native action")
                            assert(driver:poll({}) and claims==1 and turns==0,"claimed refusal cannot replay as landing")
                            checks+=2
                        end
                    end
                end
            end
            if i==1 and decision and decision.owner=="landing" and not adapter_cases[tostring(decision.ready)] then
                adapter_cases[tostring(decision.ready)]=true
                local requests={}
                receipt=clone(receipt);receipt.cursor="1";receipt.tail="1";receipt.claimed=false
                receipt.capture={known=true,controls={direction=0}}
                local reader=function(control,after)
                    if control==12 then return {capture={known=true},tail="1"} end
                    if control~=receipt.control then return nil end
                    if after and after.after~="0" then return nil end
                    return receipt
                end
                local driver=VertInput.new(reader,function(request)
                    table.insert(requests,clone(request));return true
                end,"0")
                driver.controller=clone(controller)
                local ok,why,cutoff=driver:poll({})
                assert(ok and not why and cutoff.tail=="1" and #requests==(if decision.ready then 2 else 1),"live original landing connection")
                assert(requests[1].reserve==true and requests[1].valid_until==decision.deadline
                    and requests[1].sequence=="1" and requests[1].control==receipt.control,"exact native request provenance")
                assert(driver:poll({}) and #requests==(if decision.ready then 2 else 1),"client polling cannot repeat or renew a turn")
                checks+=3
                local refused=VertInput.new(reader,function() return false,"native owner changed" end,"0")
                refused.controller=clone(controller)
                local admitted,reason=refused:poll({})
                assert(not admitted and reason=="native owner changed","native refusal cannot fall through to ground setup")
                checks+=1
                if decision.ready then
                    local attempts=0
                    local pending=VertInput.new(reader,function(request)
                        attempts+=1
                        if attempts==2 then return false,"native support is not available" end
                        return true
                    end,"0")
                    pending.controller=clone(controller)
                    assert(pending:poll({}) and pending.pending and attempts==2,
                        "a fresher unsupported wheel publication keeps the original reservation")
                    assert(pending:poll({}) and attempts==2,"unchanged original frame cannot flood native admission")
                    assert(#receipt.current.step<15,"fixture step fits exact numeric increment")
                    receipt.current=table.clone(receipt.current)
                    receipt.current.step=tostring(tonumber(receipt.current.step)+1)
                    assert(pending:poll({}) and not pending.pending and pending.completed and attempts==3,
                        "fresh original support may complete only that same reserved input")
                    checks+=3
                end
            end
        end
        -- Native history is immutable even if a Lua caller reuses its table.
        event.value.native.owner_episode="999"
        event.value.position[1]=999
        if event.value.native_ramp then event.value.native_ramp.normal[2]=999 end
    end
end
assert(flight_adapter_tested,"eligible flight input exercised")
assert(adapter_cases["true"] and adapter_cases["false"],"both immediate and reserved landing adapters exercised")
assert(Flight.level_out({}, {1,0,0})==nil and Flight.level_out({1,2,3},nil)==nil,"malformed motion proposal")
print(checks.." takeoff, flight policy and live trigger adapter checks passed")
"""
path=args.output/"takeoff-policy.luau";path.write_text(source)
subprocess.run([str(args.luau_runner),str(path)],check=True)
