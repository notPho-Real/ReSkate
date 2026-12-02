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
source="local Takeoff=(function()\n"+(root/"plugin/vert_takeoff.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
for case,scenario in cases do
    local controller=Takeoff.new()
    for index,event in scenario.events do
        local actual=controller:observe(event.value)
        local label=" case "..case.." event "..index
        assert(actual==event.phase,"phase mismatch"..label..": "..actual.." / "..event.phase);checks+=1
        for i,age in {0,150,151,4000,4001} do
            local n=event.value.native
            assert(controller:eligible(n,n.sampled_at+age)==event.eligible[i],"eligibility mismatch"..label);checks+=1
        end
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
