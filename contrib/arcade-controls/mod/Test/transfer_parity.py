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
print(#cases.." retained transfer classifications and velocities passed; no native authority granted")
'''
path = args.output/'transfer-tests.luau'
path.write_text(source)
result = subprocess.run([str(args.luau_runner), str(path)], capture_output=True, text=True)
(args.output/'transfer-tests.log').write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr, end='')
raise SystemExit(result.returncode)
