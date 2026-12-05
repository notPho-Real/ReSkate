"""Compare recovered transfer policy against the actual retained native solver."""
import argparse
from pathlib import Path
import subprocess
parser = argparse.ArgumentParser()
parser.add_argument('--reference', type=Path, required=True)
parser.add_argument('--luau-runner', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
args.output.mkdir(parents=True, exist_ok=True)
reference = subprocess.check_output([str(args.reference)], text=True)
source = 'local Transfer=(function()\n' + (root/'plugin/vert_transfer.lua').read_text() + '\nend)()\n'
source += 'local cases=(function()\n' + reference + '\nend)()\n'
source += 'local Flight=(function()\n' + (root/'plugin/vert_flight.lua').read_text() + '\nend)()\n'
source += 'local function require(name) return ({vert_transfer=Transfer,vert_flight=Flight})[name] end\n'
source += 'local Search=(function()\n' + (root/'plugin/vert_transfer_search.lua').read_text() + '\nend)()\n'
source += 'local function require(name) return ({vert_transfer=Transfer,vert_flight=Flight,vert_transfer_search=Search})[name] end\n'
source += 'local Live=(function()\n' + (root/'plugin/vert_transfer_input.lua').read_text() + '\nend)()\n'
source += '''
local counts={spine=0,hip=0,acid_drop=0}
for index,case in cases do
    local actual=Transfer.destination(case.from,case.origin,case.patch,case.direction,9.81,case.seconds)
    assert((actual and actual.action or "none")==case.action,"classification "..index)
    if actual then
        counts[actual.action]+=1
        assert(not actual.clear,"policy never grants clearance")
        for i=1,3 do assert(math.abs(actual.velocity[i]-case.velocity[i])<.00001,"velocity "..index) end
        assert(math.abs(actual.cost-case.cost)<.00001,"cost "..index)
    end
    case.patch.valid=false
    assert(not Transfer.destination(case.from,case.origin,case.patch,case.direction,9.81,case.seconds))
end
for action,count in counts do assert(count>0,"missing positive "..action) end
for _,action in {"spine","hip","acid_drop"} do
    local fixture=nil
    for _,case in cases do if case.action==action then fixture=case;break end end
    assert(fixture)
    for _,fault in {"none","asynchronous","expired","changed-ticket","lost-owner","blocked"} do
        local ticket,requests,retained=0,0,0
        local now=1000
        local source={position=fixture.from.position,velocity=fixture.from.velocity,seconds=1/60,
            native={step="1",sampled_at=1000,state=201,contacts=0,flip_known=true,flip_id=-1}}
        local controller={previous=source,origin=fixture.origin,
            direction=function() return fixture.direction end,gravity=function() return 9.81 end,
            pending=function() return fault~="lost-owner" and now<1150 end}
        local function plane(point,normal,dx,dz)
            return {point[1]+dx,point[2]-(normal[1]*dx+normal[3]*dz)/normal[2],point[3]+dz}
        end
        local pending=nil
        local function query(request)
            if request.operation=="poll" then
                local result=pending;pending=nil
                if fault=="changed-ticket" then result.ticket="99999" end
                return result
            end
            requests+=1;ticket+=1
            assert(request.sequence=="7" and request.session=="1" and request.epoch=="2")
            assert(request.valid_until<=1150)
            if request.retain_ticket then retained+=1 end
            local count=#request.rays
            if request.operation=="begin" and fault=="blocked" then return nil end
            local result={ticket=tostring(ticket),count=count,completed=count,status=if request.operation=="observe" then "observed" else "clear"}
            if request.operation=="observe" then
                result.surfaces={}
                if count==9 then
                    for _,ray in request.rays do
                        local point={}
                        for i=1,3 do point[i]=(ray.from[i]+ray.to[i])*.5 end
                        table.insert(result.surfaces,{valid=true,point=point,normal=fixture.patch.normal,group=1})
                    end
                else
                    assert(count==5 or count==15)
                    local normal=if count==15 then {0,1,0} else fixture.patch.normal
                    local center=if count==15 then {0,math.max(fixture.origin.point[2],fixture.patch.point[2]),0} else fixture.patch.point
                    for i=1,count do
                        local offsets={{0,0},{-.025,0},{.025,0},{0,-.025},{0,.025}}
                        local offset=offsets[(i-1)%5+1]
                        table.insert(result.surfaces,{valid=true,point=plane(center,normal,offset[1],offset[2]),normal=normal,group=1})
                    end
                end
            end
            if fault=="asynchronous" or fault=="expired" or fault=="changed-ticket" then
                pending=result
                return {ticket=result.ticket,count=count,completed=0,status="pending"}
            end
            return result
        end
        local driver=Live.new(query,{session="1",epoch="2"})
        local held,status,failed
        for turn=1,250 do
            local ok,a,b=pcall(function() return driver:poll({observed_at=now,current={step="1"}},
                {control=17,sequence="7",deadline=1150},controller) end)
            if not ok then failed=true;break end
            held,status=a,b
            if status~="pending" then break end
            now+=if fault=="expired" then 151 else .1
        end
        if fault=="none" or fault=="asynchronous" then
            assert(status=="ready" and held.plan.action==action,"live selected "..action.." "..fault)
            assert(held.plan.destination.valid and #held.plan.destination.samples==9 and retained>0)
            assert(held.deadline<=held.source.native.sampled_at+50 and held.sequence=="7")
            if action~="acid_drop" then assert(#held.plan.crest==3) end
        elseif fault=="changed-ticket" then assert(failed,"changed native ticket must be refused")
        else assert(not held,"failed prerequisite cannot return a motion plan") end
        driver:cancel();assert(not driver.thread and not driver.sequence)
    end
end
local searches=0
local budgeted_transfers=0
for _,hz in {30,60,120} do for _,action in {"spine","hip","acid_drop"} do for _,dense in {false,true} do for _,warm in {false,true} do
for _,fault in (if warm then {"none","blocked","removed","normal","crest","changed-ticket","input-expired"} else {"none"}) do
    local fixture=nil
    for _,case in cases do if case.action==action then fixture=case;break end end
    local now,budget,ticket,pending,floors=1000,64,0,nil,0
    local source={position=fixture.from.position,velocity=fixture.from.velocity,seconds=1/hz,
        native={step="1",sampled_at=1000,state=201,contacts=0,flip_known=true,flip_id=-1}}
    local controller={previous=source,origin=fixture.origin,takeoff={},
        direction=function() return fixture.direction end,gravity=function() return 9.81 end,
        eligible=function() return now<1000 end,
        pending=function() return now<1150 end}
    local function query(request)
        if now>=1000 and request.operation=="begin" and fault=="blocked" then return nil end
        if request.operation~="poll" then
            ticket+=1;pending={request=request,ticket=tostring(ticket),completed=0}
            if request.operation=="observe" and #request.rays==5 then floors+=1;pending.found=dense or floors==1 end
        else assert(request.ticket==pending.ticket) end
        if now>=pending.request.valid_until then return nil end
        local count=#pending.request.rays
        if pending.request.sequence=="0" then
            assert(pending.request.operation=="observe" and not pending.request.retain_ticket)
            assert(pending.request.valid_until<=source.native.sampled_at+50,"pre-input observation source lifetime")
        else
            assert(pending.request.sequence=="7" and pending.request.valid_until<=1150,"original trigger deadline")
        end
        local spend=math.min(budget,count-pending.completed)
        budget-=spend;pending.completed+=spend
        local complete=pending.completed==count
        local result={ticket=pending.ticket,count=count,completed=pending.completed,
            status=if not complete then "pending" elseif pending.request.operation=="begin" then "clear" else "observed"}
        if now>=1000 and request.operation=="poll" and fault=="changed-ticket" then result.ticket="99999" end
        if complete and pending.request.operation=="observe" then
            result.surfaces={}
            for i,ray in pending.request.rays do
                if count==5 and not pending.found then result.surfaces[i]={valid=false};continue end
                local normal=if count==15 then {0,1,0} else fixture.patch.normal
                local point={}
                if count==9 then
                    for axis=1,3 do point[axis]=(ray.from[axis]+ray.to[axis])*.5 end
                else
                    local center=if count==15 then {0,math.max(fixture.origin.point[2],fixture.patch.point[2]),0} else fixture.patch.point
                    local offsets={{0,0},{-.025,0},{.025,0},{0,-.025},{0,.025}}
                    local offset=offsets[(i-1)%5+1]
                    point={center[1]+offset[1],center[2]-(normal[1]*offset[1]+normal[3]*offset[2])/normal[2],center[3]+offset[2]}
                end
                result.surfaces[i]={valid=true,point=point,normal=normal,group=1}
                if now>=1000 and ((count==9 and fault=="removed") or (count==15 and fault=="crest")) then
                    result.surfaces[i].valid=false
                elseif now>=1000 and count==9 and fault=="normal" then result.surfaces[i].normal={0,0,0} end
            end
        end
        return result
    end
    local driver=Live.new(query,{session="1",epoch="2"})
    if warm then
        for turn=1,30 do
            budget=64;now=800+(turn-1)*1000/hz
            source.native.sampled_at=math.floor(now);source.native.step=tostring(turn)
            driver:prepare({observed_at=now,current={step=tostring(turn)}},controller)
            if driver.discovery and driver.discovery.patches then break end
        end
        assert(driver.discovery and driver.discovery.patches and floors==25,"complete bounded discovery before edge at "..hz)
        for _,field in {"owner_episode","airborne_episode","air_departure","selection_revision"} do
            local old=source.native[field];source.native[field]="changed"
            assert(not driver:discovery_current(),"pre-input "..field.." invalidates copied proposals")
            source.native[field]=old
        end
        for _,field in {"origin","takeoff"} do
            local old=controller[field];controller[field]={}
            assert(not driver:discovery_current(),"pre-input "..field.." replacement invalidates copied proposals")
            controller[field]=old
        end
        local old=source.position;source.position={old[1]+9,old[2],old[3]}
        assert(not driver:discovery_current(),"discovery movement bound")
        source.position=old
        local direction=controller.direction
        controller.direction=function() return {-fixture.direction[1],0,-fixture.direction[3]} end
        assert(not driver:discovery_current(),"travel reversal invalidates discovery")
        controller.direction=direction
        local observed=driver.snapshot.observed_at
        driver.snapshot.observed_at=driver.discovery.started-1
        assert(not driver:discovery_current(),"discovery cannot cross clock rollback")
        driver.snapshot.observed_at=driver.discovery.started+301
        assert(not driver:discovery_current(),"discovery cache has a bounded lifetime")
        driver.snapshot.observed_at=observed
        assert(driver:discovery_current(),"negative controls do not fabricate a replacement cache")
    end
    local held,status,failed
    for turn=1,30 do
        budget=64;now=(if fault=="input-expired" then 1150 else 1000)+(turn-1)*1000/hz
        source.native.sampled_at=math.floor(now);source.native.step=tostring(turn)
        local ok,a,b=pcall(function() return driver:poll({observed_at=now,current={step=tostring(turn)}},
            {control=17,sequence="7",deadline=1150},controller) end)
        if not ok then failed=true;break end
        held,status=a,b
        if status~="pending" then break end
    end
    if fault=="changed-ticket" then assert(failed and not held,"post-edge ticket changes cannot reuse discovery authority")
    elseif fault=="blocked" or fault=="input-expired" then assert(not held,"discovery cannot bypass clearance/input expiry")
    elseif fault=="removed" or fault=="normal" or (fault=="crest" and action~="acid_drop") then
        assert(not held or held.plan.action=="level_out","changed selected geometry cannot submit a transfer")
    elseif dense and hz==30 and not warm then
        assert(not held,"dense discovery cannot extend the original input deadline")
    else
        assert(held and held.plan.action==action and status=="ready","budgeted "..action.." at "..hz)
        assert(floors==25 and held.completed==72 and now<1150,"full fan and footprint precede submission")
        assert(now-held.source.native.sampled_at<50,"budgeted transfer source lease preserved")
        if fault=="none" then budgeted_transfers+=1 end
    end
end end end end end
for _,hz in {30,60,120} do for _,gravity in {0,9.81} do
    local now,budget,ticket,pending=1000,64,0,nil
    local source={position={0,4,0},velocity={6,2,0},seconds=1/hz,
        native={step="1",sampled_at=1000,state=201,contacts=0,flip_known=true,flip_id=-1}}
    local controller={previous=source,origin={valid=true,point={0,2,0},normal={-.8,.6,0}},
        direction=function() return {1,0,0} end,gravity=function() return gravity end,
        pending=function() return now<1150 end}
    local function query(request)
        if request.operation~="poll" then
            ticket+=1;pending={request=request,ticket=tostring(ticket),completed=0}
        else assert(request.ticket==pending.ticket) end
        if now>=pending.request.valid_until then return nil end
        local count=#pending.request.rays
        local spend=math.min(budget,count-pending.completed)
        budget-=spend;pending.completed+=spend
        local complete=pending.completed==count
        local result={ticket=pending.ticket,count=count,completed=pending.completed,
            status=if not complete then "pending" elseif pending.request.operation=="begin" then "clear" else "observed"}
        if complete and pending.request.operation=="observe" then
            result.surfaces={}
            for i=1,count do result.surfaces[i]={valid=false} end
        end
        return result
    end
    local driver=Live.new(query,{session="1",epoch="2"})
    local held,status
    for turn=1,30 do
        budget=64;now=1000+(turn-1)*1000/hz
        source.native.sampled_at=math.floor(now);source.native.step=tostring(turn)
        held,status=driver:poll({observed_at=now,current={step=tostring(turn)}},
            {control=17,sequence="7",deadline=1150},controller)
        if status~="pending" then break end
    end
    assert(held and held.plan.action=="level_out" and status=="ready","budgeted natural miss fallback at "..hz)
    assert(now-held.source.native.sampled_at<50 and now<1150,"source and original-edge leases preserved")
end end
for first=1,#cases,5 do
    local case=cases[first]
    case.patch.valid=true;case.from.native={sampled_at=1000}
    case.patch.samples={}
    for i=1,9 do case.patch.samples[i]={valid=true,point=case.patch.point,normal=case.patch.normal} end
    local expected=nil
    for i=first,first+4 do
        local candidate=cases[i]
        if candidate.action~="none" and (not expected or candidate.cost<expected.cost) then expected=candidate end
    end
    local clock,blocked,changed=1000,false,false
    local queries,checks=0,0
    local query={now=function() return clock end,current=function() return not changed end,
        floor=function(rays)
            queries+=1;assert(#rays==5)
            if rays[1].from[2]>case.from.position[2]+1 then
                return {valid=true,point={0,math.max(case.origin.point[2],case.patch.point[2]),0},normal={0,1,0}}
            end
            return case.patch
        end,
        patch=function() return case.patch end,
        clear=function(rays) assert(#rays==72);return not blocked end,
        revalidate=function() checks+=1;return not changed end}
    local plan,_,status=Search.run(case.from,case.origin,case.direction,9.81,query)
    assert(status=="ready" and plan,"search result "..first)
    assert(plan.action==(expected and expected.action or "level_out"),"search classification "..first)
    if expected then
        assert(math.abs(plan.cost-expected.cost)<.00001,"minimum retained cost "..first)
        for i=1,3 do assert(math.abs(plan.velocity[i]-expected.velocity[i])<.00001) end
        assert(checks>=9,"destination owners revalidated")
    end
    blocked=true
    assert(not Search.run(case.from,case.origin,case.direction,9.81,query),"obstruction cannot grant motion")
    blocked=false;changed=true
    assert(not Search.run(case.from,case.origin,case.direction,9.81,query),"closing context fence required")
    changed=false;clock=1051
    assert(not Search.run(case.from,case.origin,case.direction,9.81,query),"selected source lease cannot renew")
    searches+=1
end
do
    local case=cases[1];local now,calls=1000,0
    local query={now=function() return now end,current=function() return true end,
        floor=function() calls+=1;now+=25;return nil end,
        clear=function(rays) assert(#rays==72);return true end}
    case.from.native={sampled_at=1000}
    local plan,cursor,status=Search.run(case.from,case.origin,case.direction,9.81,query)
    assert(not plan and cursor==1 and status=="pending" and calls==1,"miss cursor preserves25ms discovery slice")
    case.from.native.sampled_at=now
    plan,cursor,status=Search.run(case.from,case.origin,case.direction,0,query,25)
    assert(plan.action=="level_out" and status=="ready","no gravity cannot extrapolate a destination")
    assert(#Search.patch_rays({0,0,0},{0,1,0},.5)==9)
    local samples={}
    for i=1,9 do samples[i]={valid=true,point={0,0,0},normal={0,1,0}} end
    assert(Search.patch(samples,{0,1,0}))
    samples[9].point={0,.121,0};assert(not Search.patch(samples,{0,1,0}),"footprint discontinuity")
    samples[9].point={0,0,0};samples[9].valid=false
    assert(not Search.patch(samples,{0,1,0}),"missing footprint cannot bridge a gap")
end
local samples={}
for i=1,3 do samples[i]={valid=true,point={i,1,0},normal={0,1,0}} end
assert(Transfer.crest({0,1.25,0},{4,0,0},samples))
assert(not Transfer.crest({0,1.26,0},{4,0,0},samples))
samples[2].valid=false
assert(not Transfer.crest({0,1,0},{4,0,0},samples))
local case=cases[1]
case.patch.valid=true
for _,gravity in {0,2.99,60.01,math.huge,0/0} do
    assert(not Transfer.destination(case.from,case.origin,case.patch,case.direction,gravity,.8))
end
for _,seconds in {0,.249,2.501,math.huge,0/0} do
    assert(not Transfer.destination(case.from,case.origin,case.patch,case.direction,9.81,seconds))
end
case.origin.valid=false
assert(not Transfer.destination(case.from,case.origin,case.patch,case.direction,9.81,.8))
print(#cases.." retained classifications, "..searches.." complete fan/minimum-cost searches and "..budgeted_transfers.." cadence-budgeted transfers passed; no native authority granted")
'''
path = args.output/'transfer-tests.luau'
path.write_text(source)
result = subprocess.run([str(args.luau_runner), str(path)], capture_output=True, text=True)
(args.output/'transfer-tests.log').write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr, end='')
raise SystemExit(result.returncode)
