"""Compare actual Luau wallplant policy against retained C++ gameplay decisions."""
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
(args.output/"wallplant-reference.luau").write_text(reference)
source="local Plant=(function()\n"+(root/"plugin/wallplant_policy.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
for i,scenario in cases do
    local policy=Plant.new()
    for j,event in scenario do
        if event.cancel then policy:cancel() end
        local command,reason=policy:step(event.frame,event.contact,event.press)
        local label=" case "..i.." step "..j
        assert(reason==event.reason,reason.." ~= "..event.reason..label)
        assert((command~=nil)==event.ready,"admission mismatch"..label);checks+=2
        if command then
            assert(command.hold_ms==event.hold_ms,"owned hold timing differs"..label);checks+=1
            for _,field in {"after","normal","reflected","hold_forward"} do
                for axis=1,3 do
                    assert(math.abs(command[field][axis]-event[field][axis])<.00001,
                        field.." axis "..axis..label);checks+=1
                end
            end
            local original=command.before[1]
            event.frame.velocity[1]=123
            assert(command.before[1]==original,"response aliases caller velocity");checks+=1
        end
    end
end
print(checks.." wallplant policy comparisons passed; native execution remains separate")
"""
path=args.output/"wallplant-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"wallplant-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
