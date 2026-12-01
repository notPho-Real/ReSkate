"""Build the explicit presentation-only package. No development files are included."""
import argparse,hashlib,json,subprocess,zipfile
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument("--output",type=Path,required=True)
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
allowed=("reskate-plugin.json","manifest.json","README.md","LICENSE","plugin/main.lua","plugin/catalog.lua")
assert json.loads((root/"reskate-plugin.json").read_text())["permissions"]==["menu"]
args.output.mkdir(parents=True,exist_ok=True)
destination=args.output/"Arcade-Controls-presentation-preview.zip"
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
commit=subprocess.check_output(["git","-C",str(root),"rev-parse","HEAD"],text=True).strip()
assert not subprocess.check_output(["git","-C",str(root),"status","--porcelain"])
receipt=dict(product="Arcade Controls",component="presentation preview",source=commit,
             archive_sha256=hashlib.sha256(destination.read_bytes()).hexdigest(),files=files,
             gameplay_enabled=False,native_verified=False,owner_ready=False)
(args.output/"package-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps({k:v for k,v in receipt.items() if k!="files"}))
