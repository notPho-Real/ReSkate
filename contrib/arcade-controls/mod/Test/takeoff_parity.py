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
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
for case,scenario in cases do
    local controller=Takeoff.new()
    for index,event in scenario.events do
        for key,value in event.value.extra do event.value.native[key]=value end
        local actual
        if event.publication then
            local publication={at=event.at,mismatches=event.mismatches,live=event.live,observation=event.value}
            local retained
            if event.op==1 then retained=controller:landing_publication_gap(publication)
            elseif event.op==2 then retained=controller:observe_landing_publication(publication)
            else retained=controller:observe_ramp_publication(publication) end
            assert(retained==event.retained,"publication result mismatch case "..case.." event "..index);checks+=1
            actual=controller.phase
        elseif event.op==3 then
            controller:unavailable(event.at,event.value.native.owner_episode,event.value.enabled,event.value.contested)
            actual=controller.phase
        else actual=controller:observe(event.value) end
        local label=" case "..case.." event "..index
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
        -- Native history is immutable even if a Lua caller reuses its table.
        event.value.native.owner_episode="999"
        event.value.position[1]=999
        if event.value.native_ramp then event.value.native_ramp.normal[2]=999 end
    end
end
print(checks.." takeoff policy parity checks passed")
"""
path=args.output/"takeoff-policy.luau";path.write_text(source)
subprocess.run([str(args.luau_runner),str(path)],check=True)
