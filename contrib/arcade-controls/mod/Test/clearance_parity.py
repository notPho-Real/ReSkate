"""Compare Lua swept rays with the unchanged production query's sampling."""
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
source="local Flight=(function()\n"+(root/"plugin/vert_flight.lua").read_text()+"\nend)()\n"
source+="local cases=(function()\n"+reference+"\nend)()\n"
source+="""
local checks=0
for case,input in cases do
    local rays=Flight.clearance_segments(input.point,input.velocity,input.gravity,input.seconds,input.direction)
    assert((rays~=nil)==input.admitted,"sampling admission "..case);checks+=1
    if rays then
        assert(#rays==72 and #rays==#input.rays,"complete swept footprint");checks+=1
        assert(rays.clear==nil,"sampling grants no native clearance");checks+=1
        for index,ray in rays do
            for _,name in {"from","to"} do for lane=1,3 do
                assert(math.abs(ray[name][lane]-input.rays[index][name][lane])<.000001,
                    "ray "..case..":"..index..":"..name..":"..lane);checks+=1
            end end
            if index>6 then
                for lane=1,3 do
                    assert(ray.from[lane]==rays[index-6].to[lane],"no gap between segments");checks+=1
                end
            end
        end
        rays[1].from[1]+=1
        assert(input.rays[1].from[1]~=rays[1].from[1],"copied query proposal");checks+=1
    end
end
assert(Flight.clearance_segments(nil,{1,2,3},9.81,.2,{1,0,0})==nil)
assert(Flight.clearance_segments({0,0,0},{1,2,3},"9.81",.2,{1,0,0})==nil)
assert(Flight.clearance_segments({0,0,0},{0,0,0},9.81,.2,nil)==nil)
print(checks+3,"clearance policy checks passed; native admission remains independent")
"""
path=args.output/"clearance-parity.luau";path.write_text(source)
subprocess.run([str(args.luau_runner),str(path)],check=True)
