"""Exercise the real native binding module in the pinned Luau VM."""
import argparse, subprocess
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument("--luau-runner",type=Path,required=True)
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
args.output.mkdir(parents=True,exist_ok=True)
source="local modules={}\nlocal function require(name) assert(modules[name],name); return modules[name] end\n"
for name in ("incident_debug","wipeout_recovery","bindings","selection","input_history","setup","setup_input","launch_input","push","push_input","physics_input","manual_balance","manual_control","balance_input","balance_hud","grind_balance","balance_turn_input","camera_follow","camera_orbit","camera_input","ramp_support","vert_landing","vert_takeoff","vert_trigger","vert_flight","vert_input","wallplant_policy","wallplant_input","wallplant_pose","casper_balance","casper_motion","casper_pose","casper_seed","casper_input","casper_phase","casper_runtime"):
    source+="modules["+repr(name)+"]=(function()\n"+(root/("plugin/"+name+".lua")).read_text()+"\nend)()\n"
source+="do\nlocal Diagnostic=modules.incident_debug\nlocal Hud=modules.balance_hud\n"+(root/"Test/diagnostic_retention.lua").read_text()+"\nend\n"
source+="do\nlocal Diagnostic=modules.incident_debug\n"+(root/"Test/score_continuity.lua").read_text()+"\nend\n"
source+="do\nlocal Diagnostic=modules.incident_debug\n"+(root/"Test/cached_recorder.lua").read_text()+"\nend\n"
source+="do\nlocal History=modules.input_history\n"+(root/"Test/input_history.lua").read_text()+"\nend\n"
source+="local SetupInput=modules.setup_input\n"+(root/"Test/setup_input.lua").read_text()+"\n"
source+="do\nlocal LaunchInput=modules.launch_input\n"+(root/"Test/launch_input.lua").read_text()+"\nend\n"
source+="do\nlocal PushInput=modules.push_input\n"+(root/"Test/push_input.lua").read_text()+"\nend\n"
source+="do\nlocal PhysicsInput=modules.physics_input\n"+(root/"Test/physics_input.lua").read_text()+"\nend\n"
source+="do\nlocal BalanceInput=modules.balance_input\n"+(root/"Test/balance_input.lua").read_text()+"\nend\n"
source+="do\n"+(root/"Test/grind_balance.lua").read_text()+"\nend\n"
source+="do\nlocal BalanceHud=modules.balance_hud\n"+(root/"Test/balance_hud.lua").read_text()+"\nend\n"
source+="do\nlocal CameraInput=modules.camera_input\n"+(root/"Test/camera_input.lua").read_text()+"\nend\n"
source+="do\n"+(root/"Test/balance_turn_input.lua").read_text()+"\nend\n"
source+="do\n"+(root/"Test/wallplant_input.lua").read_text()+"\nend\n"
source+="do\n"+(root/"Test/wallplant_pose.lua").read_text()+"\nend\n"
source+="local Program=(function()\n"+(root/"plugin/native_program.lua").read_text()+"\nend)()\n"+(root/"Test/native_program.lua").read_text()
source+="\ndo\n"+(root/"Test/casper_runtime.lua").read_text()+"\nend\n"
source+="\ndo\n"+(root/"Test/owner_incident.lua").read_text()+"\nend\n"
path=args.output/"native-program-tests.luau"
path.write_text(source)
result=subprocess.run([str(args.luau_runner),str(path)],capture_output=True,text=True)
(args.output/"native-program-tests.log").write_text(result.stdout+result.stderr)
print(result.stdout+result.stderr,end="")
raise SystemExit(result.returncode)
