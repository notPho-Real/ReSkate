"""Compare Lua ramp qualification with retained native contact policy."""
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
(args.output/"ramp-reference.luau").write_text(reference)
source="local Ramp=(function()\n"+(root/"plugin/ramp_support.lua").read_text()+"\nend)()\n"
source+="local rows=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
for index,row in rows do
    local actual=Ramp.qualify(row.contacts,row.board,row.up)
    assert((actual~=nil)==(row.expected~=false),"ramp admission mismatch "..index)
    checks+=1
    if actual then
        for _,field in {"point","normal"} do for i=1,3 do
            assert(math.abs(actual[field][i]-row.expected[field][i])<=.000001,"ramp vector mismatch "..index)
            checks+=1
        end end
    end
end
for _,state in {0,100,101,103,200,201} do for _,contacts in {0,0x4000,0x8000,0xc000,0x10000} do
    assert(Ramp.riding(state,contacts)==((state==100 or state==103) and (contacts==0x4000 or contacts==0x8000 or contacts==0xc000)))
    checks+=1
end end
local valid=rows[1]
for _,bad in {false,{}, {0/0,0,0},{math.huge,0,0},{100001,0,0}} do
    assert(Ramp.qualify(valid.contacts,bad,valid.up)==nil)
    assert(Ramp.qualify(valid.contacts,valid.board,bad)==nil)
    checks+=2
end
local too_many={}
for i=1,65 do too_many[i]=valid.contacts[1] end
assert(Ramp.qualify(too_many,valid.board,valid.up)==nil)
print((checks+1).." ramp policy parity checks passed")
"""
path=args.output/"ramp-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"ramp-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
