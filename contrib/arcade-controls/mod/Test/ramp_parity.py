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
source+="local Window=(function()\n"+(root/"plugin/vert_landing.lua").read_text()+"\nend)()\n"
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
local function original_step()
    local row=step()
    row.context={valid=true,state=100,mode=1,contacts=0xc000,request_flags=0,sampled_at=1000,
        owner_episode="9007199254740993",contact_revision="7",action_revision="8",step="9007199254740993",
        selection_revision="9007199254740997",flip_known=true,flip_id=-1,
        airborne=false,rail_family=false,airborne_episode="9",air_departure="10"}
    row.motion.velocity={2,-1,3}
    return row
end
for fault=0,10 do
    local row=original_step()
    if fault==1 then row.contacts.records[2].owner_known=false
    elseif fault==2 then row.contacts.records[1].owner_known=false;row.contacts.records[2].owner_known=false
    elseif fault==3 then row.contacts.records[2].identity_valid=false
    elseif fault==4 then row.contacts.records[1].identity_valid=false;row.contacts.records[2].identity_valid=false
    elseif fault==5 then row.contacts.known=false
    elseif fault==6 then row.contacts.sampled_at=899
    elseif fault==7 then row.context.state=201;row.context.airborne=true;row.context.contacts=0
    elseif fault==8 then row.contacts.records[2].bone=4
    elseif fault==9 then row.contacts.records[2].kind=11
    elseif fault==10 then row.contacts.state_after=103 end
    local observed=Ramp.observation(row,true,false)
    assert(observed and observed.enabled and not observed.contested)
    assert(observed.supported==(fault==0 or fault==1 or fault==2 or fault==3 or fault==8 or fault==9))
    assert(observed.has_shape==observed.supported and observed.ramp_valid==(fault==0))
    assert(observed.position[1]==0 and row.motion.board_position[1]==99)
    row.context.sampled_at=9999;row.motion.root_position[1]=999
    assert(observed.native.sampled_at==1000 and observed.position[1]==0)
    checks+=5
end
for fault=1,6 do
    local row=original_step()
    if fault==1 then row.context.valid=false
    elseif fault==2 then row.context.sampled_at=999
    elseif fault==3 then row.motion.known=false
    elseif fault==4 then row.motion.root_known=false
    elseif fault==5 then row.motion.root_position[1]=0/0
    elseif fault==6 then row.motion.velocity[1]=math.huge end
    assert(Ramp.observation(row,true,false)==nil);checks+=1
end
-- Publication-local group numbers cannot become persistent identities.
for _,id in {"0","9007199254740999","18446744073709551615"} do
    local row=original_step()
    row.contacts.records[1].surface_revision=id
    row.contacts.records[2].surface_revision=id
    local observation=Ramp.observation(row,true,false)
    assert(observation.native_ramp.contacts[1].surface_revision==id)
    assert(observation.native_ramp.contacts[2].surface_revision==id and observation.surface_revision==id)
    row.contacts.records[1].point[1]=99
    assert(observation.native_ramp.contacts[1].point[1]<0)
    row.contacts.records[2].owner_known=false
    assert(Ramp.observation(row,true,false).surface_revision=="0")
    checks+=4
end
local missing=Ramp.observation(original_step(),true,false)
assert(missing.surface_revision=="0" and missing.native_ramp.contacts[1].surface_revision=="0")
checks+=1
for _,seconds in {false,0,-1,0/0,math.huge,1.1} do
    local row=original_step();row.seconds=seconds
    assert(Ramp.observation(row,true,false)==nil);checks+=1
end
for fault=0,9 do
    local row=original_step()
    row.context.state=201;row.context.mode=2;row.context.airborne=true;row.context.contacts=0
    row.publication={known=true,at=1008,state=100,mode=1,contacts=0xc000,request_flags=0,mismatches=224,
        motion=row.motion,support=row.contacts}
    row.publication.support.sampled_at=1008
    if fault==1 then row.publication.known=false
    elseif fault==2 then row.publication.at=999
    elseif fault==3 then row.publication.at=1151
    elseif fault==4 then row.context.valid=false
    elseif fault==5 then row.publication.motion.root_known=false
    elseif fault==6 then row.publication.motion.velocity[1]=0/0
    elseif fault==7 then row.publication.mismatches=512
    elseif fault==8 then row.publication.support.sampled_at=1009
    elseif fault==9 then row.publication.support.state_after=103 end
    local observed=Ramp.publication(row,true,false)
    assert((observed~=nil)==(fault==0 or fault>=8));checks+=1
    if observed then
        assert(observed.at==1008 and observed.live.state==100 and observed.mismatches==224)
        assert(observed.observation.native.state==201 and observed.observation.native.airborne)
        assert(observed.observation.native.sampled_at==1000 and observed.observation.supported==(fault==0))
        assert(not Ramp.observation(row,true,false).supported)
        row.context.state=999;row.motion.root_position[1]=999
        assert(observed.observation.native.state==201 and observed.observation.position[1]==0)
        checks+=5
    end
end
local disabled=Ramp.observation(original_step(),false,true)
assert(disabled and not disabled.enabled and disabled.contested);checks+=1
-- The same SDK rows retain a ground publication before contact appears.
local row=original_step();row.context.state=201;row.context.mode=2;row.context.contacts=0
row.context.airborne=true;row.contacts.known=false
local window=Window.new();window:begin(Ramp.observation(row,true,false))
for i=1,4 do
    row.at=1000+50*i;row.context.sampled_at=row.at
    row.context.step="900719925474099"..tostring(3+i)
    window:observe(Ramp.observation(row,true,false))
end
row.at=1216;row.context.sampled_at=row.at;row.context.step="9007199254740998"
row.context.state=100;row.context.mode=1;row.context.contacts=0xc000
row.context.airborne=false;row.context.air_departure="11"
local edge=table.clone(row.context)
window:observe(Ramp.observation(row,true,false))
assert(window:contact_publication_pending(row.context,row.at) and not window:ready(row.context,row.at))
row.at=1232;row.context.sampled_at=row.at;row.context.step="9007199254740999"
row.contacts.known=true;row.contacts.sampled_at=row.at
window:observe(Ramp.observation(row,true,false))
assert(window:ready(row.context,row.at) and window:deadline(edge,1216,row.context,row.at)==1466)
checks+=2
print((checks+1).." ramp policy parity checks passed")
"""
path=args.output/"ramp-parity.luau";path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],text=True,capture_output=True)
(args.output/"ramp-parity.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
