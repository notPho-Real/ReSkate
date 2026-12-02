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
-- Original-history adapter: root and reference translations deliberately differ.
local function step()
    return {at=1000,seconds=1/60,context={state=100,contacts=0xc000},
        motion={known=true,root_known=true,root_position={0,0,0},board_position={99,99,99},board_up={0,1,0}},
        contacts={known=true,publication="9",sampled_at=999,seconds=1/60,state=100,state_after=100,
            records={
                {point={-.3,0,0},normal={0,1,0},bone=0,kind=1,world_group=1,shape_group=1,owner_group=1,
                    identity_valid=true,static_body=true,categories_known=true,owner_known=true},
                {point={.3,0,0},normal={0,1,0},bone=1,kind=1,world_group=1,shape_group=2,owner_group=2,
                    identity_valid=true,static_body=true,categories_known=true,owner_known=true}}}}
end
for _,rate in {30,60,120} do
    local row=step();row.seconds=1/rate;row.contacts.seconds=math.floor(1000000000/rate)*1e-9
    assert(Ramp.from_step(row)~=nil);checks+=1
end
for _,delta in {0,8*2^-23,9*2^-23} do
    local row=step();row.seconds=.03125;row.contacts.seconds=row.seconds+delta
    assert((Ramp.from_step(row)~=nil)==(delta<=8*2^-23));checks+=1
end
for fault=1,16 do
    local row=step()
    if fault==1 then row.motion.root_known=false
    elseif fault==2 then row.contacts.known=false
    elseif fault==3 then row.context.state=201
    elseif fault==4 then row.context.contacts=0
    elseif fault==5 then row.contacts.seconds=1/30
    elseif fault==6 then row.contacts.sampled_at=1001
    elseif fault==7 then row.contacts.sampled_at=899
    elseif fault==8 then row.contacts.state_after=103
    elseif fault==9 then row.contacts.records[2].identity_valid=false
    elseif fault==10 then row.contacts.records[2].static_body=false
    elseif fault==11 then row.contacts.records[2].categories_known=false
    elseif fault==12 then row.contacts.records[2].owner_known=false
    elseif fault==13 then row.contacts.records[2].bone=4
    elseif fault==14 then row.contacts.records[2].kind=5
    elseif fault==15 then row.contacts.records[2].world_group=2
    else row.contacts.records[2].owner_group=0 end
    assert(Ramp.from_step(row)==nil,"history adapter admitted invalid contact "..fault);checks+=1
end
print((checks+1).." ramp policy parity checks passed")
"""
path=args.output/"ramp-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"ramp-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
