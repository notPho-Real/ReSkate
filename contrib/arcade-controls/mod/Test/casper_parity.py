"""Replay Casper balance admission and drag against the retained native policy."""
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
(args.output/"casper-reference.luau").write_text(reference)
source="local Casper=(function()\n"+(root/"plugin/casper_balance.lua").read_text()+"\nend)()\n"
source+="local function require(name) assert(name==\"casper_balance\");return Casper end\n"
source+="local Phase=(function()\n"+(root/"plugin/casper_phase.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="local Motion=(function()\n"+(root/"plugin/casper_motion.lua").read_text()+"\nend)()\n"
source+="""
local scalar=buffer.create(4)
local motion_checks=0
for name,keys in cases.motion do
    assert(#keys==#Motion[name] and table.isfrozen(Motion[name]))
    for i,key in keys do
        assert(table.isfrozen(Motion[name][i]))
        for channel,value in key do
            buffer.writef32(scalar,0,value)
            assert(Motion[name][i][channel]==buffer.readf32(scalar,0),"unchanged pose control "..name.."/"..i.."/"..channel)
            motion_checks+=1
        end
    end
end
assert(table.isfrozen(Motion))
print(motion_checks.." authored Casper motion controls preserved; live pose solving remains separate")
local checks=0
for i,event in cases.admission do
    assert(Casper.supported(event.context)==event.supported,"support mismatch "..i)
    assert(math.abs(Casper.friction(event.context.native,event.surface)-event.friction)<.000001,
        "drag mismatch "..i)
    checks+=2
end
for episode,events in cases.drag do
    local drag=Casper.new_drag()
    for step,event in events do
        if event.reset then drag:reset() end
        local delta=drag:step(event.seconds,event.speed,event.rolling)
        assert(math.abs(delta-event.delta)<.000002,
            "drag budget mismatch "..episode.."/"..step..": "..delta.." vs "..event.delta)
        assert(delta<=0,"Casper drag cannot compensate native losses")
        checks+=1
    end
end
for i,event in cases.selection do
    local phase,result=Casper.select(event.phase,event.context,event.request,event.clips)
    assert(result==event.result,"phase disposition mismatch "..i..": "..result.." vs "..event.result)
    assert((result~="selected" and phase==nil) or phase==event.selected,"phase selection mismatch "..i)
    checks+=1
end
print(checks.." Casper admission/material/drag/selection comparisons passed; native execution remains separate")
"""
source+=(root/"Test/casper_phase.lua").read_text()
source+="local Input=(function()\n"+(root/"plugin/casper_input.lua").read_text()+"\nend)()\n"
source+=(root/"Test/casper_input.lua").read_text()

source+="local function load_seed(build)\nlocal function require(name) if name==\"casper_balance\" then return Casper end; assert(name==\"casper_pose\");return {build=build} end\nreturn (function()\n"+(root/"plugin/casper_seed.lua").read_text()+"\nend)()\nend\n"
source+=(root/"Test/casper_seed.lua").read_text()+"\n"

path=args.output/"casper-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"casper-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
