"""Run the actual plugin in the pinned Luau VM with bounded menu fixtures."""
import argparse,json,subprocess
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument("--luau-runner",type=Path,required=True)
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
manifest=json.loads((root/"reskate-plugin.json").read_text())
assert manifest==dict(api=1,side="client",entry="plugin/main.lua",permissions=[
    "menu","overlay","input","input.write","skater.read","skater.control","skater.animation",
    "events.physics","events.physics.geometry","world.raycast","world.physics.observe","camera","files","events.tricks"])
catalog=(root/"plugin/catalog.lua").read_text()
main=(root/"plugin/main.lua").read_text()
test=(root/"Test/presentation.lua").read_text()
assert test.count("-- MAIN")==1
combined="local modules={}\nlocal function require(name) assert(modules[name],name);return modules[name] end\n"
for name in ("incident_debug","wipeout_recovery","bindings","selection","input_history","setup","setup_input","launch_input","push","push_input",
        "physics_input","manual_balance","manual_control","balance_input","balance_hud","grind_balance","balance_turn_input","camera_follow",
        "camera_orbit","camera_input","ramp_support","vert_landing","vert_takeoff","vert_trigger",
        "vert_flight","vert_input","wallplant_policy","wallplant_input","wallplant_pose","casper_balance","casper_phase",
        "casper_motion","casper_pose","casper_input","casper_seed","casper_runtime","native_program"):
    combined+="modules["+repr(name)+"]=(function()\n"+(root/("plugin/"+name+".lua")).read_text()+"\nend)()\n"
combined+="local catalog = (function()\n"+catalog+"\nend)()\n"+test.replace("-- MAIN",main)
args.output.mkdir(parents=True,exist_ok=True)
script=args.output/"presentation-tests.luau"
script.write_text(combined)
result=subprocess.run([str(args.luau_runner),str(script)],text=True,capture_output=True)
(args.output/"presentation-tests.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
