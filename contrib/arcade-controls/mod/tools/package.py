"""Build the explicit experimental Luau gameplay package. Exclude development files."""
import argparse,hashlib,json,re,subprocess,zipfile
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
modules=("main","incident_debug","wipeout_recovery","catalog","native_program","bindings","selection","input_history","setup","setup_input",
    "launch_input","push","push_input","physics_input","manual_balance","manual_control","balance_input",
    "balance_hud","grind_balance","balance_turn_input","camera_follow","camera_orbit","camera_input","ramp_support","vert_landing",
    "vert_takeoff","vert_trigger","vert_flight","vert_input",
    "wallplant_policy","wallplant_input","wallplant_pose","casper_balance","casper_phase","casper_motion","casper_pose","casper_input","casper_seed","casper_runtime")
allowed=("reskate-plugin.json","manifest.json","README.md","LICENSE")+tuple("plugin/"+name+".lua" for name in modules)
assert json.loads((root/"reskate-plugin.json").read_text())["permissions"]==[
    "menu","overlay","input","input.write","skater.read","skater.control","skater.animation",
    "events.physics","events.physics.geometry","world.raycast","world.physics.observe","camera","files","events.tricks"]
for name in modules:
    dependencies=re.findall(r'require\(["\']([a-z_]+)["\']\)',(root/("plugin/"+name+".lua")).read_text())
    assert all(dependency in modules for dependency in dependencies),"missing packaged module"
commit=subprocess.check_output(["git","-C",str(root),"rev-parse","HEAD"],text=True).strip()
assert not subprocess.check_output(["git","-C",str(root),"status","--porcelain"])
args.output.mkdir(parents=True,exist_ok=True)
destination=args.output/"Arcade-Controls-experimental.zip"
assert not destination.exists(), "preserve previous package artifacts"
files={}
with zipfile.ZipFile(destination,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
    for name in allowed:
        source=root/name
        assert source.is_file() and not source.is_symlink()
        data=source.read_bytes()
        if name!="LICENSE":
            assert all(value not in data for value in (b"/Volumes/",b"/Users/",b"192.168.",b"-----BEGIN PRIVATE KEY"))
        info=zipfile.ZipInfo("arcade-controls/"+name,date_time=(1980,1,1,0,0,0))
        info.compress_type=zipfile.ZIP_DEFLATED
        info.external_attr=0o100644<<16
        archive.writestr(info,data)
        files[name]=hashlib.sha256(data).hexdigest()
with zipfile.ZipFile(destination) as archive:
    assert set(archive.namelist())=={"arcade-controls/"+name for name in allowed}
    for name,digest in files.items():
        assert hashlib.sha256(archive.read("arcade-controls/"+name)).hexdigest()==digest
receipt=dict(product="Arcade Controls",component="Luau gameplay",source=commit,
             archive_sha256=hashlib.sha256(destination.read_bytes()).hexdigest(),files=files,
             gameplay_available=True,enabled_by_default=False,native_verified=False,owner_ready=False)
(args.output/"package-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps({k:v for k,v in receipt.items() if k!="files"}))
