"""Replay Lua landing admission against the retained production C++ policy."""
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
(args.output/"landing-reference.luau").write_text(reference)
source="local Window=(function()\n"+(root/"plugin/vert_landing.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
local ages={0,99,100,101,150,151,179,180,181,249,250,251,430,431}
for case,scenario in cases do
    local window=Window.new()
    for index,event in scenario.events do
        local n=event.value.native
        local label=" case "..case.." event "..index.." "..event.op
        local returned
        if event.op=="begin" then window:begin(event.value)
        elseif event.op=="observe" then window:observe(event.value)
        elseif event.op=="publication" then returned=window:publication(n,event.at)
        elseif event.op=="support_publication" then returned=window:support_publication(event.value)
        elseif event.op=="approach" then returned=window:approach(n,event.patch)
        else error("unknown replay operation") end
        if event.returned~=nil then
            assert(returned==event.returned,"method result mismatch"..label);checks+=1
        end
        local expected=event.expected
        assert(window:available(n,n.sampled_at)==expected.available,"available mismatch"..label)
        assert(window:ready(n,n.sampled_at)==expected.ready,"ready mismatch"..label)
        assert(window:contact_publication_pending(n,n.sampled_at)==expected.pending,"pending mismatch"..label)
        assert(window:support_publication_at()==expected.support_at,"support witness mismatch"..label)
        checks+=4
        for i,age in ages do
            local current=table.clone(n);current.sampled_at+=age
            assert(window:deadline(n,n.sampled_at,current,current.sampled_at)==expected.deadlines[i],
                "deadline mismatch"..label.." age "..age)
            assert(window:deadline(event.origin,event.origin.sampled_at,current,current.sampled_at)==expected.air_deadlines[i],
                "original airborne-edge deadline mismatch"..label.." age "..age)
            checks+=2
        end
    end
end
-- begin/observe copy source observations: later client mutation cannot renew
-- the original witness or turn a known air episode into a newer one.
local first=cases[1].events[1].value
local window=Window.new()
window:begin(first)
local original=table.clone(first.native)
first.native.owner_episode="999"
first.velocity[2]=99
assert(window:flight(original) and not window:flight(first.native))
checks+=1
print(checks.." landing policy replay comparisons passed")
"""
path=args.output/"landing-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"landing-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
